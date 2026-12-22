#include <RealityEngine/Console/ConsoleCommands.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/CVar/CVarText.h>
#include <RealityCore/CVar/ICVar.h>
#include <RealityEngine/Console/ConsoleArguments.h>
#include <RealityEngine/Console/ConsoleOutput.h>

#include <algorithm>
#include <format>
#include <utility>

namespace reality::engine
{
namespace
{

using core::LogLevel;

char ToLower(char character) noexcept
{
    return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
}

bool EqualsIgnoringCase(char left, char right) noexcept
{
    return ToLower(left) == ToLower(right);
}

bool StartsWithIgnoringCase(std::string_view text, std::string_view prefix) noexcept
{
    return text.size() >= prefix.size()
        && std::equal(prefix.begin(), prefix.end(), text.begin(), EqualsIgnoringCase);
}

bool ContainsIgnoringCase(std::string_view text, std::string_view part) noexcept
{
    return std::search(text.begin(), text.end(), part.begin(), part.end(), EqualsIgnoringCase) != text.end();
}

// The rule of the names of the CVars: dot-separated parts of ASCII letters, digits and '_'.
bool IsValidName(std::string_view name) noexcept
{
    bool isPartEmpty = true;
    for (const char character : name)
    {
        if (character == '.')
        {
            if (isPartEmpty)
            {
                return false;
            }
            isPartEmpty = true;
            continue;
        }
        const char lower = ToLower(character);
        if (!((lower >= 'a' && lower <= 'z') || (character >= '0' && character <= '9') || character == '_'))
        {
            return false;
        }
        isPartEmpty = false;
    }
    return !isPartEmpty;
}

constexpr std::string_view LayerName(core::CVarLayer layer) noexcept
{
    switch (layer)
    {
    case core::CVarLayer::Default: return "default";
    case core::CVarLayer::Project: return "Engine.ini";
    case core::CVarLayer::Scalability: return "scalability";
    case core::CVarLayer::User: return "user .ini";
    case core::CVarLayer::CommandLine: return "command line";
    case core::CVarLayer::Runtime: return "runtime";
    }
    return "?";
}

constexpr std::string_view TypeName(core::CVarType type) noexcept
{
    switch (type)
    {
    case core::CVarType::Bool: return "bool";
    case core::CVarType::Int: return "int";
    case core::CVarType::Float: return "float";
    case core::CVarType::String: return "text";
    }
    return "?";
}

void Describe(const core::CVarRegistry& registry, const core::ICVar& cvar, ConsoleOutput& output)
{
    const auto layer = registry.GetActiveLayer(cvar.GetName()).value_or(core::CVarLayer::Default);
    output.Add(LogLevel::Info,
               std::format("{} = {} ({}, default {})\n  {}", cvar.GetName(), core::CVarText::Format(cvar.GetValue()),
                           LayerName(layer), core::CVarText::Format(cvar.GetDefaultValue()), cvar.GetHelp()));
}

// The answer to an assignment or a reset: the final value and, unless it was applied, why.
void Report(const core::ICVar& cvar, core::CVarSetResult result, std::string_view text, ConsoleOutput& output)
{
    const std::string_view name = cvar.GetName();
    const std::string value = core::CVarText::Format(cvar.GetValue());
    switch (result)
    {
    case core::CVarSetResult::Applied:
        output.Add(LogLevel::Info, std::format("{} = {}", name, value));
        break;
    case core::CVarSetResult::Shadowed:
        output.Add(LogLevel::Warning,
                   std::format("{} = {}: stored, but a higher layer hides it", name, value));
        break;
    case core::CVarSetResult::NotFound:
        output.Add(LogLevel::Error, std::format("No CVar is called {}", name));
        break;
    case core::CVarSetResult::InvalidValue:
        output.Add(LogLevel::Error, std::format("'{}' is not a valid {} for {}, which is still {}", text,
                                                TypeName(cvar.GetType()), name, value));
        break;
    case core::CVarSetResult::Rejected:
        output.Add(LogLevel::Error,
                   std::format("{} cannot be changed while running ({}), it is still {}", name,
                               core::HasFlag(cvar.GetFlags(), core::CVarFlags::StartupOnly) ? "StartupOnly"
                                                                                             : "DevelopmentOnly",
                               value));
        break;
    }
}

} // namespace

ConsoleCommands::ConsoleCommands(core::CVarRegistry& cvars)
    : m_cvars(cvars)
{
    Add({"reset", "reset <cvar>: removes the value set while running.",
         [this](const ConsoleArguments& arguments, ConsoleOutput& output) {
             const core::ICVar* const cvar =
                 arguments.values.size() == 1 ? m_cvars.Find(arguments.values.front()) : nullptr;
             if (cvar == nullptr)
             {
                 output.Add(LogLevel::Error, "Usage: reset <cvar>");
                 return;
             }
             Report(*cvar, m_cvars.Clear(cvar->GetName(), core::CVarLayer::Runtime), {}, output);
         }});
    Add({"find", "find <text>: lists the CVars and commands whose name or help has the text.",
         [this](const ConsoleArguments& arguments, ConsoleOutput& output) {
             if (arguments.values.empty())
             {
                 output.Add(LogLevel::Error, "Usage: find <text>");
                 return;
             }
             const std::string& text = arguments.values.front();
             std::size_t found = 0;
             for (const std::string& name : FindNames({}))
             {
                 const auto command = m_commands.find(name);
                 const core::ICVar* const cvar = command == m_commands.end() ? m_cvars.Find(name) : nullptr;
                 const std::string_view help = cvar != nullptr ? cvar->GetHelp()
                     : command != m_commands.end()             ? std::string_view(command->second.help)
                                                               : std::string_view();
                 if (ContainsIgnoringCase(name, text) || ContainsIgnoringCase(help, text))
                 {
                     output.Add(LogLevel::Info, std::format("{}  {}", name, help));
                     ++found;
                 }
             }
             output.Add(LogLevel::Info, std::format("{} found", found));
         }});
    Add({"help", "help [name]: explains a command or CVar, or how to use the console.",
         [this](const ConsoleArguments& arguments, ConsoleOutput& output) {
             if (arguments.values.empty())
             {
                 output.Add(LogLevel::Info, "<cvar>: shows it. <cvar> <value>: sets it. Tab completes, Up and Down "
                                            "go through the history.");
                 for (const auto& [name, command] : m_commands)
                 {
                     output.Add(LogLevel::Info, command.help);
                 }
                 return;
             }
             const std::string& name = arguments.values.front();
             if (const auto command = m_commands.find(name); command != m_commands.end())
             {
                 output.Add(LogLevel::Info, command->second.help);
             }
             else if (const core::ICVar* const cvar = m_cvars.Find(name))
             {
                 Describe(m_cvars, *cvar, output);
             }
             else
             {
                 output.Add(LogLevel::Error, std::format("Unknown command or CVar: {}", name));
             }
         }});
    Add({"clear", "clear: empties the console.",
         [](const ConsoleArguments&, ConsoleOutput& output) { output.Clear(); }});
}

bool ConsoleCommands::Add(ConsoleCommand command)
{
    const bool isAccepted = IsValidName(command.name) && command.function != nullptr
        && m_cvars.Find(command.name) == nullptr && !m_commands.contains(command.name);
    REALITY_ASSERT_MSG(isAccepted, "A command needs a function and a valid name that nothing else has");
    if (!isAccepted)
    {
        return false;
    }
    std::string name = command.name;
    m_commands.emplace(std::move(name), std::move(command));
    return true;
}

bool ConsoleCommands::Remove(std::string_view name)
{
    REALITY_ASSERT_MSG(!m_isExecuting, "A command must not remove commands");
    if (m_isExecuting)
    {
        return false;
    }
    const auto found = m_commands.find(name);
    if (found == m_commands.end())
    {
        return false;
    }
    m_commands.erase(found);
    return true;
}

void ConsoleCommands::Execute(std::string_view line, ConsoleOutput& output)
{
    const std::optional<ConsoleArguments> arguments = ConsoleArguments::Parse(line);
    if (!arguments)
    {
        if (line.find_first_not_of(" \t") != std::string_view::npos)
        {
            output.Add(LogLevel::Error, "A quote is not closed");
        }
        return;
    }
    if (const auto command = m_commands.find(arguments->name); command != m_commands.end())
    {
        const bool wasExecuting = std::exchange(m_isExecuting, true);
        command->second.function(*arguments, output);
        m_isExecuting = wasExecuting;
        return;
    }
    const core::ICVar* const cvar = m_cvars.Find(arguments->name);
    if (cvar == nullptr)
    {
        output.Add(LogLevel::Error, std::format("Unknown command or CVar: {}", arguments->name));
        return;
    }
    if (arguments->rest.empty())
    {
        Describe(m_cvars, *cvar, output);
        return;
    }
    std::string_view text = arguments->rest;
    if (cvar->GetType() == core::CVarType::String)
    {
        if (text.size() >= 2 && text.front() == '"' && text.back() == '"')
        {
            text = text.substr(1, text.size() - 2);
        }
    }
    else if (arguments->values.size() == 1)
    {
        text = arguments->values.front();
    }
    Report(*cvar, m_cvars.SetFromText(cvar->GetName(), text, core::CVarLayer::Runtime), text, output);
}

std::vector<std::string> ConsoleCommands::FindNames(std::string_view prefix) const
{
    std::vector<std::string> names;
    for (const auto& [name, command] : m_commands)
    {
        if (StartsWithIgnoringCase(name, prefix))
        {
            names.push_back(name);
        }
    }
    for (const core::ICVar* const cvar : m_cvars.GetAll())
    {
        // The command wins over a CVar with its name.
        if (StartsWithIgnoringCase(cvar->GetName(), prefix) && !m_commands.contains(cvar->GetName()))
        {
            names.emplace_back(cvar->GetName());
        }
    }
    std::sort(names.begin(), names.end());
    return names;
}

} // namespace reality::engine
