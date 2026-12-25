#include <RealityCore/Project/GameContentCommandLine.h>

#include <RealityCore/Platform/Paths.h>

#include <cstddef>
#include <utility>

namespace reality::core
{

std::string GameContentCommandLine::Take(std::vector<std::string>& arguments, GameContentRequest& request)
{
    GameContentRequest result = request;
    std::vector<std::string> others;
    bool hasProject = false;
    bool hasLibrary = false;
    bool hasProfile = false;
    for (std::size_t i = 0; i < arguments.size(); ++i)
    {
        const std::string& name = arguments[i];
        if (name != "--project" && name != "--library" && name != "--profile")
        {
            others.push_back(name);
            continue;
        }
        bool& isGiven = name == "--project" ? hasProject : name == "--library" ? hasLibrary : hasProfile;
        if (isGiven)
        {
            return name + " is given twice";
        }
        isGiven = true;
        if (i + 1 >= arguments.size() || arguments[i + 1].empty() || arguments[i + 1].starts_with("--"))
        {
            return "Missing value of " + name;
        }
        const std::string& value = arguments[++i];
        if (name == "--profile")
        {
            result.m_profile = value;
            continue;
        }
        const auto path = Paths::FromUtf8(value);
        if (!path)
        {
            return "Invalid value of " + name;
        }
        (name == "--project" ? result.m_project : result.m_library) = *path;
    }
    if (!hasProject && (hasLibrary || hasProfile))
    {
        return "--library and --profile need --project";
    }
    arguments = std::move(others);
    request = std::move(result);
    return {};
}

} // namespace reality::core
