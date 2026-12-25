#pragma once

#include "Material/MaterialInstance.h"

#include <RealityCore/Formats/AssetId.h>

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <memory>

namespace reality::core
{
class MaterialShaderRegistry;
class MaterialView;
}

namespace reality::rendercore
{
class GeneratedShaderSource;
}

namespace reality::rhi
{
class ResourceUploader;
}

namespace reality::renderer
{

class MaterialPrograms;
class TextureResources;
struct MaterialParameterChange;
struct RendererContext;

// The materials of the assets, by id: masters, instances and their blocks, all in one raw buffer.
//
// The first block is the default material, which has the program of core::CorePbrMaterial::kShader: a dielectric of base
// color 0.5, perceptual roughness 0.5 and metallic 0.
//
// The buffer has canHaveRawViews and is bound as RawBuffer_SRV in SceneBindings::kMaterialsSlot. Blocks have different
// sizes, so they are allocated in units of core::MaterialLayout::kBlockAlignment.
//
// Ownership: SceneResources. Everything given to the functions but the uploader, the view and the textures must outlive
// it. Threads: the Render Thread.
class MaterialLibrary
{
public:
    // Creates the buffer, with the default material. nullptr, with the reason logged, if it failed.
    // generated: receives the shaders of the materials that bring their own.
    // registry: frozen, and with core::CorePbrMaterial::kShader (asserted).
    static std::unique_ptr<MaterialLibrary> Create(const RendererContext& context,
                                                   const core::MaterialShaderRegistry& registry,
                                                   MaterialPrograms& programs,
                                                   rendercore::GeneratedShaderSource& generated,
                                                   rhi::ResourceUploader& uploader);
    ~MaterialLibrary();

    MaterialLibrary(const MaterialLibrary&) = delete;
    MaterialLibrary& operator=(const MaterialLibrary&) = delete;

    // id: not there yet (asserted). The textures must be loaded, and so must the parent: it keeps their indices and a
    // copy of its values. SceneAssetUpdates never releases them before the material.
    //
    // Logged as warnings, once for each load. The first two return false, and nothing is kept:
    // - A shader that is not registered, or that comes in the file and cannot be used.
    // - A parent that is not there, or that has a parent itself.
    // - Parameters, textures and options that the shader does not have, of another type or out of range: ignored.
    // - A blend mode that the shader base cannot have: Opaque.
    // - Another shader, blend mode, sides or options than those of the parent: the ones of the parent are used.
    // - A texture that is not 2D: as if the file did not have it. In an instance, the one of the master stays.
    bool Load(core::AssetId id, const core::MaterialView& view, const TextureResources& textures);

    // Changes a value in the block of the material and, if it is a master, in those of the instances that follow it. No
    // draw nor pipeline changes. Does nothing if the material is not there, because its load failed. If the shader does
    // not have the parameter, or with another type: ignored, and logged as a warning once for each load and name.
    void ChangeParameter(const MaterialParameterChange& change);

    // Changes every time that ChangeParameter does something to a Masked material: its holes may be others, so what was
    // drawn with them and is kept, such as the shadow maps, is outdated.
    std::uint32_t GetMaskVersion() const noexcept;

    // Does nothing if it is not there, because its load failed. Its instances must have been released before (asserted).
    void Release(core::AssetId id);

    // Instead of Release, if it is loaded again before the next FinishReplacements. While the pipelines of the new one are
    // missing, Find gives the previous one, with its block and its program: neither the fallback nor half of each is seen.
    // The textures of the previous one must stay as long as IsReplacing.
    void BeginReplacement(core::AssetId id);

    // Once per frame, after the loads and MaterialPrograms::Update: forgets the previous ones whose new pipelines are ready,
    // or have failed. A master and its instances have the same program, so they change at once. Whether some Find changed.
    bool FinishReplacements();
    bool IsReplacing() const noexcept;

    // Records the copies of what has changed since the last call, each block once. After all the loads, releases and
    // changes of a frame. false, with the reason logged, if it failed.
    bool Upload(rhi::ResourceUploader& uploader);

    // The default material if it is not there or id is zero.
    MaterialInstance Find(core::AssetId id) const noexcept;

    // Always in the ShaderResource state. It changes when it grows: ask for it after every Upload.
    nvrhi::IBuffer* GetBuffer() const noexcept;

    std::size_t GetCount() const noexcept; // Without the default one.

private:
    struct Impl;
    explicit MaterialLibrary(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::renderer
