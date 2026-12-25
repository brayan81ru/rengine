#pragma once

#include <RealityCore/Project/ProjectDescriptor.h>

#include <filesystem>

namespace reality::core
{

// What a running game reads of its project, whether it is a project in development or a deployed game. See
// GameContentLocator. The shaders and the scalability profiles of the engine are of the application, not of the project.
struct GameContent
{
    ProjectDescriptor m_descriptor{};
    std::filesystem::path m_configFile{}; // For ConfigSessionDesc. May not exist.
    std::filesystem::path m_scalabilityFile{}; // Empty: the one of the engine.
    std::filesystem::path m_layersFile{}; // May not exist.
    std::filesystem::path m_cookedDirectory{}; // With Assets.rmanifest. May not exist: whoever opens it reports it.
};

} // namespace reality::core
