#include <RealityEngine/Project/ProjectSettings.h>

#include <RealityCore/CVar/CVar.h>

namespace reality::engine
{
namespace
{

core::CVar<std::string> CVarStartupScene("sys.Project.StartupScene", "",
                                         "Logical path of the scene that the game starts with. Empty: none.");

} // namespace

std::string ProjectSettings::GetStartupScene()
{
    return CVarStartupScene.Get();
}

} // namespace reality::engine
