#pragma once

#include "Material/MaterialProgramId.h"

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace reality::core
{
class MaterialShaderRegistry;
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
// Ownership: SceneRenderer. registry must outlive it. Threads: the Render Thread.
class MaterialPrograms
{
public:
    // The shading model of Core_PBR, and of the pixels that no other pass has to light.
    static constexpr std::uint32_t kStandardShadingModel = 0;
    // They are stored in 8 bits, in the alpha of GBuffer::surface.
    static constexpr std::uint32_t kMaxShadingModels = 256;

    // Adds the passes and, to them, the fallback and every program of the registry with its default options. Blocks
    // until those are ready. nullptr, with the reason logged, if the fallback failed or there are too many shading
    // models. The others that fail are logged and use the fallback.
    //
    // registry: frozen (asserted).
    static std::unique_ptr<MaterialPrograms> Create(const core::MaterialShaderRegistry& registry,
                                                    std::span<IMaterialPass* const> passes);
    ~MaterialPrograms();

    // The one of a material shader with the default values of its options. shader: valid for the registry.
    static MaterialProgram MakeDefaultProgram(const core::MaterialShaderRegistry& registry,
                                              const core::MaterialShaderDesc& shader);

    MaterialPrograms(const MaterialPrograms&) = delete;
    MaterialPrograms& operator=(const MaterialPrograms&) = delete;

    // The id of the program, the same one for equal programs. A new one is requested to every pass, without blocking.
    MaterialProgramId Request(const MaterialProgram& program);

    // Once per frame, after PipelineLibrary::Update and before drawing.
    void Update();

    // The program itself if all its pipelines are ready, and otherwise Fallback.
    MaterialProgramId GetUsable(MaterialProgramId id) const noexcept;

    // How many are ready. It only grows, and when it does, something that was drawn with the fallback no longer is.
    std::uint32_t GetReadyCount() const noexcept;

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
