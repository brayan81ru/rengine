#pragma once

#include "FakeAssetSource.h"
#include "MemoryLogSink.h"
#include "ScopedLogSink.h"
#include "TestAssets.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Formats/EngineContent.h>
#include <RealityCore/Threading/ThreadPool.h>

#include <cstdint>
#include <memory>
#include <string>

// Sets r.RenderAssets.RetainedFrames while alive.
class ScopedRetainedFrames
{
public:
    explicit ScopedRetainedFrames(std::int32_t frames)
    {
        reality::core::CVarRegistry::Get().Set(kName, reality::core::CVarValue{frames},
                                               reality::core::CVarLayer::Runtime);
    }

    ~ScopedRetainedFrames() { reality::core::CVarRegistry::Get().Clear(kName, reality::core::CVarLayer::Runtime); }

    ScopedRetainedFrames(const ScopedRetainedFrames&) = delete;
    ScopedRetainedFrames& operator=(const ScopedRetainedFrames&) = delete;

private:
    static constexpr const char* kName = "r.RenderAssets.RetainedFrames";
};

// A mesh with two slots, the first with a material that uses a texture and the second without one, and a loader.
struct SceneFixture
{
    FakeAssetSource source;
    reality::core::AssetId mesh =
        source.Add({"Box.rmesh", reality::core::AssetType::Mesh, TestMesh().Build(), 0, {}});
    reality::core::AssetId material = source.Add(
        {"Props/Box/Painted.rmat", reality::core::AssetType::Material, TestMaterial().Build(), 0, {}});
    reality::core::AssetId other =
        source.Add({"Other.rmat", reality::core::AssetType::Material, TestMaterial().Build(), 0, {}});
    reality::core::AssetId texture = source.Add(
        {"Props/Box/Wood.dds", reality::core::AssetType::Texture, TestTexture::Sample(), 0, {}});
    // What a slot without material shows, without a texture.
    reality::core::AssetId grid = source.Add({std::string(reality::core::EngineContent::kDefaultMaterialPath),
                                              reality::core::AssetType::Material, TestMaterial().Build(), 0, {}});
    std::shared_ptr<MemoryLogSink> log = std::make_shared<MemoryLogSink>();
    ScopedLogSink scopedLog{log};
    reality::core::ThreadPool workers{1};
    reality::core::AssetLoader loader{source, workers};

    // Returns once the load of an asset has finished. The handle keeps it loaded for the caller.
    template <reality::core::AssetView T>
    reality::core::AssetHandle<T> Wait(reality::core::AssetId id)
    {
        reality::core::AssetHandle<T> handle = loader.Load<T>(id);
        loader.Wait(handle);
        return handle;
    }
};
