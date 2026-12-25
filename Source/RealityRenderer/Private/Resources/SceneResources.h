#pragma once

#include "GpuScene/MeshTables.h"
#include "Material/MaterialLibrary.h"
#include "Resources/TextureResources.h"

#include <RealityRHI/Resources/ResourceUploader.h>

#include <memory>

namespace reality::core
{
class MaterialShaderRegistry;
}

namespace reality::rendercore
{
class GeneratedShaderSource;
}

namespace reality::renderer
{

class MaterialPrograms;
struct RendererContext;
struct SceneAssetUpdates;

// The assets of a scene on the GPU: applies the changes of each frame. See SceneRenderer::ApplyAssets.
//
// Ownership: SharedRenderResources. Threads: the Render Thread.
class SceneResources
{
public:
    // nullptr, with the reason logged, if the buffer of materials or a table of meshes could not be created.
    // registry, programs and generated: see MaterialLibrary::Create.
    static std::unique_ptr<SceneResources> Create(const RendererContext& context,
                                                  const core::MaterialShaderRegistry& registry,
                                                  MaterialPrograms& programs,
                                                  rendercore::GeneratedShaderSource& generated);

    SceneResources(const SceneResources&) = delete;
    SceneResources& operator=(const SceneResources&) = delete;

    // Releases meshes, materials and textures; then loads textures, materials and meshes; then changes the
    // parameters of the materials; and submits the copies. It
    // submits earlier too, between two assets, when more than r.Upload.MaxRetainedMemory is pending.
    bool Apply(const SceneAssetUpdates& updates);

    // After MaterialPrograms::Update: see MaterialLibrary::FinishReplacements. The textures that were released meanwhile
    // are freed when no material is waiting.
    bool FinishReplacements();

    const TextureResources& GetTextures() const noexcept { return m_textures; }
    const MaterialLibrary& GetMaterials() const noexcept { return *m_materials; }
    const MeshTables& GetMeshes() const noexcept { return *m_meshes; }

private:
    explicit SceneResources(const RendererContext& context);

    rhi::ResourceUploader m_uploader;
    TextureResources m_textures;
    // Filled by Create.
    std::unique_ptr<MaterialLibrary> m_materials;
    std::unique_ptr<MeshTables> m_meshes;
};

} // namespace reality::renderer
