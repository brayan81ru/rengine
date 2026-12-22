// Offline asset cooker. It only translates the command line: the work is in Cook/Cooker.
#include <Cook/CookCommandLine.h>
#include <Cook/CookSettingsCVars.h>
#include <Cook/Cooker.h>

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Config/CVarCommandLine.h>
#include <RealityCore/Platform/PlatformCommandLine.h>

#include <cstdio>
#include <string>
#include <vector>

namespace
{

constexpr int kExitSuccess = 0;
constexpr int kExitCookFailed = 1;
constexpr int kExitBadArguments = 2;

} // namespace

int main()
{
    using namespace reality;

    const auto arguments = core::PlatformCommandLine::GetArguments();
    if (!arguments)
    {
        std::fputs("AssetCooker: cannot read the command line\n", stderr);
        return kExitBadArguments;
    }
    std::string error;
    const auto request = cooker::CookCommandLine::Parse(*arguments, error);
    if (!request)
    {
        std::fprintf(stderr, "AssetCooker: %s\n%s\n", error.c_str(), cooker::CookCommandLine::Usage());
        return kExitBadArguments;
    }
    if (request->showHelp)
    {
        std::puts(cooker::CookCommandLine::Usage());
        return kExitSuccess;
    }
    if (!core::CVarCommandLine::Load(*arguments, core::CVarRegistry::Get()).empty())
    {
        std::fputs("AssetCooker: malformed --cvar option\n", stderr);
        return kExitBadArguments;
    }

    cooker::CookReport report;
    const bool succeeded = cooker::Cooker::Run(*request, cooker::CookSettingsCVars::Read(), report);
    for (const std::string& warning : report.GetWarnings())
    {
        std::fprintf(stderr, "warning: %s\n", warning.c_str());
    }
    for (const std::string& message : report.GetErrors())
    {
        std::fprintf(stderr, "error: %s\n", message.c_str());
    }
    return succeeded ? kExitSuccess : kExitCookFailed;
}
