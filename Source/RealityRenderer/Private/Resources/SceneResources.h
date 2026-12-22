#pragma once

#include "Resources/MaterialResources.h"
#include "Resources/MeshResources.h"
#include "Resources/TextureResources.h"

#include <RealityRHI/Resources/ResourceUploader.h>

#include <memory>

namespace reality::renderer
{

struct RendererContext;
struct SceneAssetUpdates;

// The assets of a scene on the GPU: applies the changes of each frame. See SceneRenderer::ApplyAssets.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class SceneResources
{
public:
    // nullptr, with the reason logged, if the buffer of materials could not be created.
    static std::unique_ptr<SceneResources> Create(const RendererContext& context);

    SceneResources(const SceneResources&) = delete;
    SceneResources& operator=(const SceneResources&) = delete;

    // Releases meshes, materials and textures; then loads textures, materials and meshes; and submits the copies. It
    // submits earlier too, between two assets, when more than r.Upload.MaxRetainedMemory is pending.
    bool Apply(const SceneAssetUpdates& updates);

    const TextureResources& GetTextures() const noexcept { return m_textures; }
    const MaterialResources& GetMaterials() const noexcept { return m_materials; }
    const MeshResources& GetMeshes() const noexcept { return m_meshes; }

private:
    explicit SceneResources(const RendererContext& context);

    rhi::ResourceUploader m_uploader;
    TextureResources m_textures;
    MaterialResources m_materials;
    MeshResources m_meshes;
};

} // namespace reality::renderer
