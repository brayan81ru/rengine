#include <RealityCore/Config/ConfigSession.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Config/CVarCommandLine.h>
#include <RealityCore/Config/CVarIniFile.h>
#include <RealityCore/Config/ConfigSessionDesc.h>
#include <RealityCore/Config/IniDocument.h>
#include <RealityCore/Config/LogCategoryCVars.h>
#include <RealityCore/Config/ScalabilityController.h>
#include <RealityCore/Log/CoreLogCategories.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <optional>
#include <string>

namespace reality::core
{
namespace
{

std::string Describe(const std::filesystem::path& path)
{
    return Paths::ToUtf8(path).value_or("?");
}

// Profiles without values. Used when there is no file, so that the controller does not also report
// each section as missing.
IniDocument MakeEmptyProfiles()
{
    std::string text;
    for (std::size_t i = 0; i < ScalabilityController::kProfileCount; ++i)
    {
        text += '[';
        text += ScalabilityController::GetName(static_cast<ScalabilityProfile>(i));
        text += "]\n";
    }
    return IniDocument::Parse(text);
}

IniDocument ReadProfiles(const std::filesystem::path& path)
{
    if (path.empty())
    {
        return MakeEmptyProfiles();
    }
    const std::optional<std::string> text = FileSystem::ReadText(path);
    if (!text)
    {
        REALITY_LOG(LogCore, Warning, "Missing or unreadable scalability file '{}'", Describe(path));
        return MakeEmptyProfiles();
    }
    IniDocument profiles = IniDocument::Parse(*text);
    if (const std::vector<std::size_t>& malformed = profiles.GetMalformedLines(); !malformed.empty())
    {
        REALITY_LOG(LogCore, Warning, "Config file '{}': ignored {} malformed lines, the first is line {}",
                    Describe(path), malformed.size(), malformed.front());
    }
    return profiles;
}

} // namespace

ConfigSession::ConfigSession(CVarRegistry& registry, const ConfigSessionDesc& desc)
    : m_registry(registry)
    , m_userFile(desc.m_userFile)
{
    if (!desc.m_projectFile.empty() &&
        CVarIniFile::Load(desc.m_projectFile, CVarLayer::Project, registry) == ConfigLoadResult::NotFound)
    {
        REALITY_LOG(LogCore, Warning, "Missing project config file '{}'", Describe(desc.m_projectFile));
    }
    if (!m_userFile.empty())
    {
        m_canSaveUser = CVarIniFile::Load(m_userFile, CVarLayer::User, registry) != ConfigLoadResult::Unreadable;
    }
    CVarCommandLine::Load(desc.m_arguments, registry);
    m_logCategoryCVars = std::make_unique<LogCategoryCVars>(registry);
    m_scalability = std::make_unique<ScalabilityController>(registry, ReadProfiles(desc.m_scalabilityFile));
}

ConfigSession::~ConfigSession()
{
    // A failure is already logged.
    static_cast<void>(SaveUser());
    m_scalability.reset();
    m_logCategoryCVars.reset();
}

bool ConfigSession::SaveUser()
{
    if (m_userFile.empty())
    {
        return true;
    }
    if (!m_canSaveUser)
    {
        REALITY_LOG(LogCore, Error, "User settings not saved: '{}' could not be read at startup",
                    Describe(m_userFile));
        return false;
    }
    if (!CVarIniFile::Save(m_userFile, CVarLayer::User, m_registry))
    {
        REALITY_LOG(LogCore, Error, "Cannot write user settings to '{}'", Describe(m_userFile));
        return false;
    }
    return true;
}

} // namespace reality::core
