#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialProgramRef.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEngine/RenderBridge/GeneratedShaderLoader.h>

#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <vector>

using namespace reality;

TEST_CASE("GeneratedShaderLoader: the graphs that a list names are read once, and what is not there is a warning")
{
    const std::filesystem::path directory = REALITY_MATERIAL_GRAPH_DIR;
    if (!std::filesystem::exists(directory / "Assets.rmanifest"))
    {
        MESSAGE("Skipped: there is no cooker to make the material graphs");
        return;
    }
    core::AssetLoadError error = core::AssetLoadError::None;
    const auto source = core::LooseAssetSource::Open(directory, error);
    REQUIRE(source);
    core::ThreadPool workers(2);
    core::AssetLoader loader(*source, workers);
    core::MaterialShaderRegistry registry;
    core::CoreMaterialShaders::Register(registry);
    registry.Freeze();

    std::string graph;
    for (const auto& file : std::filesystem::directory_iterator(directory / "Materials"))
    {
        if (file.path().extension() == ".rmat")
        {
            graph = "Materials/" + file.path().filename().string();
            break;
        }
    }
    REQUIRE_FALSE(graph.empty());

    const std::vector<core::MaterialProgramRef> programs{
        {graph, {}}, {graph, {}}, {"Core_PBR", {}}, {"Materials/Gone.rmat", {}}};
    std::vector<std::string> warnings;
    const auto shaders = engine::GeneratedShaderLoader::Load(loader, programs, registry, warnings);
    REQUIRE(shaders.size() == 1);
    CHECK(shaders[0].m_desc->m_name == graph);
    CHECK_FALSE(shaders[0].m_entries.empty());
    REQUIRE(warnings.size() == 1);
    CHECK(warnings[0].find("Materials/Gone.rmat") != std::string::npos);
}
