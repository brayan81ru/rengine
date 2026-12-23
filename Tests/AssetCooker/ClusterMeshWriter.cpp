// Writes, in the directory of the command line, the models that the tests of the renderer need as cooked meshes with
// clusters: the build cooks them, because those tests cannot use the cooker.
#include "TestModels.h"

#include <RealityCore/Platform/PlatformCommandLine.h>

#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{

bool Write(const std::filesystem::path& path, const std::vector<std::byte>& bytes)
{
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    file.close();
    return !file.fail();
}

} // namespace

int main()
{
    const auto arguments = reality::core::PlatformCommandLine::GetArguments();
    if (!arguments || arguments->size() != 1)
    {
        std::fputs("ClusterMeshWriter: it needs a directory\n", stderr);
        return 1;
    }
    const std::string& name = (*arguments)[0];
    const std::filesystem::path directory(std::u8string(name.begin(), name.end()));
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error || !Write(directory / "Sphere.glb", TestModels::Sphere(80))
        || !Write(directory / "Cube.glb", TestModels::Cube(24)) || !Write(directory / "Grid.glb", TestModels::Grid()))
    {
        std::fputs("ClusterMeshWriter: the models could not be written\n", stderr);
        return 1;
    }
    return 0;
}
