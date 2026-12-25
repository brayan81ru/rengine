// The sources of a few materials in a temporary directory, cooked by the cooker itself.
#pragma once

#include "ScopedTempDirectory.h"

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformProcess.h>
#include <RealityEditor/Assets/AssetCatalog.h>

#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

struct MaterialProject
{
    MaterialProject()
    {
        namespace core = reality::core;
        const std::filesystem::path sandbox(REALITY_PROJECT_DIR);
        REQUIRE(core::FileSystem::CreateDirectories(sources / "Materials"));
        REQUIRE(core::FileSystem::CreateDirectories(sources / "Textures"));
        std::filesystem::copy(sandbox / "Assets" / "Editor", sources / "Editor",
                              std::filesystem::copy_options::recursive);
        std::filesystem::copy_file(sandbox / "Assets" / "Props" / "Checker.png", sources / "Textures" / "Checker.png");
        Write("Materials/Paint.rmaterial", R"({
    "shader": "Core_PBR",
    "parameters": {
        "BaseColorFactor": [0.75, 0.04, 0.03, 1.0],
        "MetallicFactor": 0.0,
        "RoughnessFactor": 0.2
    },
    "textures": { "BaseColorTexture": "Textures/Checker.dds" }
})");
        Write("Materials/Blue.rmatinst", R"({
    "parent": "Materials/Paint.rmat",
    "parameters": { "BaseColorFactor": [0.03, 0.12, 0.7, 1.0] }
})");
        Cook();
    }

    void Write(std::string_view path, std::string_view text) const
    {
        REQUIRE(reality::core::FileSystem::WriteText(sources / path, text));
    }

    void Cook() const
    {
        namespace core = reality::core;
        const std::vector<std::string> arguments{"--source", *core::Paths::ToUtf8(sources), "--output",
                                                 *core::Paths::ToUtf8(cooked), "--index", *core::Paths::ToUtf8(index)};
        const core::ProcessResult result = core::PlatformProcess::Run(
            *core::Paths::FromUtf8(REALITY_COOKER_EXECUTABLE), arguments, std::chrono::minutes(2));
        INFO(result.output);
        REQUIRE(result.exitCode == 0);
    }

    reality::editor::AssetCatalogDesc CatalogDesc() const
    {
        reality::editor::AssetCatalogDesc desc;
        desc.m_cookedDirectory = cooked;
        desc.m_indexFile = index;
        desc.m_roots.push_back({sources, {}});
        return desc;
    }

    ScopedTempDirectory directory;
    std::filesystem::path sources = directory.GetPath() / "Assets";
    std::filesystem::path cooked = directory.GetPath() / "Cooked";
    std::filesystem::path index = directory.GetPath() / "Index.json";
};

inline const reality::editor::AssetCatalogEntry& FindAsset(const reality::editor::AssetCatalog& catalog,
                                                           std::string_view cookedPath)
{
    const auto* const entry = catalog.Find(reality::core::AssetId::FromPath(cookedPath));
    REQUIRE(entry != nullptr);
    return *entry;
}
