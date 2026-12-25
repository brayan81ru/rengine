#pragma once

#include "Material/MaterialProgramId.h"

#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace reality::core
{
class MaterialShaderRegistry;
struct MaterialProgramRef;
struct MaterialShaderDesc;
struct ShaderBaseDesc;
}

namespace reality::renderer
{

class IMaterialPass;
struct MaterialProgram;

// The programs that the materials use, each one once, and whether they can be drawn already.
//
// The bucket of a draw (InstanceDrawData::bucket, DrawBatchKey) is
//   program * MeshPipelineVariant::kCount + MeshPipelineVariant::ToIndex
// so draws are grouped by pipeline, and the calls of the CPU grow with the programs and not with the materials.
//
// While a pipeline of a program is missing, in any pass, its objects are drawn with the fallback in all of them: if the
// depth prepass and the G-buffer used different shaders, their depths or their holes would not be the same. That is why
// passes ask GetUsable and do not look at their own pipelines. The answer only changes in Update.
//
// Programs are never removed, as the pipelines of PipelineLibrary: their number is bounded by the different shaders and
// options, not by the materials, and one that comes back is ready.
//
// Ownership: SharedRenderResources. registry must outlive it. Threads: the Render Thread.
class MaterialPrograms
{
public:
    // The shading model of Core_PBR, and of the pixels that no other pass has to light.
    static constexpr std::uint32_t kStandardShadingModel = 0;
    // They are stored in 8 bits, in the alpha of GBuffer::surface.
    static constexpr std::uint32_t kMaxShadingModels = 256;

    // Adds the passes and, to them, the fallback, as Required, and every program of the registry with its default options, as
    // Predicted. It does not wait: nothing can be drawn until the fallback is ready. nullptr, with the reason logged, if the
    // fallback has failed already or there are too many shading models. The others that fail are logged and use the fallback.
    //
    // registry: frozen (asserted). It must outlive this.
    static std::unique_ptr<MaterialPrograms> Create(const core::MaterialShaderRegistry& registry,
                                                    std::span<IMaterialPass* const> passes);
    ~MaterialPrograms();

    // Those of another view, with the same types as those of Create: they are given all the programs, as Predicted, and from
    // then on they decide too whether one is usable. They must be removed before they are destroyed.
    void AddPasses(std::span<IMaterialPass* const> passes);
    void RemovePasses(std::span<IMaterialPass* const> passes) noexcept; // Also those of Create.

    // The one of a material shader with the default values of its options. shader: valid for the registry.
    static MaterialProgram MakeDefaultProgram(const core::MaterialShaderRegistry& registry,
                                              const core::MaterialShaderDesc& shader);

    MaterialPrograms(const MaterialPrograms&) = delete;
    MaterialPrograms& operator=(const MaterialPrograms&) = delete;

    // The id of the program, the same one for equal programs. It is requested to every pass as
    // PipelineUrgency::InUse, without waiting, or raised to it if it was there.
    // generated: the description of a shader that is not of the registry, which is kept to name it. nullptr: it is of it.
    MaterialProgramId Request(const MaterialProgram& program,
                              std::shared_ptr<const core::MaterialShaderDesc> generated = nullptr);

    // Requests as PipelineUrgency::Predicted those that the game is going to use, so that no material has to wait for them
    // later. Those that the registry does not have, or with an option that it does not know, are logged and skipped.
    // Those of core::GeneratedMaterialShader::IsGeneratedName are those of generated with that name, whose code must be in
    // its source already. One that is not there is logged and only counts as foreseen.
    void Prewarm(std::span<const core::MaterialProgramRef> programs,
                 std::span<const core::GeneratedMaterialShader> generated = {});

    // Those that Request added after the first Prewarm: the list of the game did not foresee them. Each one once, logged
    // when it arrives. Empty before a Prewarm.
    std::span<const core::MaterialProgramRef> GetUnforeseen() const noexcept;

    // Once per frame, after PipelineLibrary::Update and before any view draws.
    void Update();

    // The program itself if all its pipelines are ready, and otherwise Fallback.
    MaterialProgramId GetUsable(MaterialProgramId id) const noexcept;

    // Whether some of its pipelines are still being created, and none has failed.
    bool IsPending(MaterialProgramId id) const noexcept;

    // Whether its objects must not be drawn at all, nor have a shadow: r.Pipelines.HideUnready, and its pipelines are
    // pending. One that failed is drawn with the fallback, because it would never appear.
    bool IsHidden(MaterialProgramId id) const noexcept;
    bool HasHidden() const noexcept;

    // Whether the pipelines with mesh shaders of all those that are ready can be used. Otherwise the clusters of the frame need
    // ClusterBackend::IndexBuffer. Once it is true, a new program is not usable until its own are ready, because changing the
    // backend for some frames would allocate its buffers.
    bool AreMeshletsReady() const noexcept;

    // Changes, in Update, when something is drawn in another way: what was drawn with the old one is not valid.
    std::uint32_t GetVersion() const noexcept;

    const MaterialProgram& Get(MaterialProgramId id) const noexcept;
    std::uint32_t GetCount() const noexcept; // Ids are in [0, GetCount()).

    // Bases with the same m_lightingShader share it. Numbered in the order of the registry, only for this run: nothing
    // stores them, and shaders read them from MaterialBlockHeader and from the constants of the lighting pass.
    std::uint32_t GetShadingModel(const core::ShaderBaseDesc& shaderBase) const noexcept;

    // The base that gives the lighting shader of each shading model, by its number. LightingPass draws once for each one
    // that is in use, and each draw only lights the pixels with its number.
    const std::vector<const core::ShaderBaseDesc*>& GetShadingModels() const noexcept;

private:
    struct Impl;
    explicit MaterialPrograms(std::unique_ptr<Impl> impl) noexcept;

    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::renderer
