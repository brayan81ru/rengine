#include <RealityCore/Platform/PlatformFileDialog.h>

namespace reality::core
{

// No native dialog yet: the tools ask for the path.
std::optional<std::vector<std::filesystem::path>> PlatformFileDialog::OpenFiles(std::string_view /*title*/,
                                                                                std::string_view /*patterns*/)
{
    return std::nullopt;
}

std::optional<std::vector<std::filesystem::path>> PlatformFileDialog::OpenFolders(std::string_view /*title*/)
{
    return std::nullopt;
}

} // namespace reality::core
