#pragma once

#include "Environment/EnvironmentPrefilter.h"
#include "Environment/EnvironmentTextures.h"
#include "ShaderTypes/EnvironmentConstants.h"

#include <nvrhi/nvrhi.h>

#include <cstdint>
#include <memory>
#include <unordered_set>

namespace reality::rendercore
{
class RenderGraph;
}

namespace reality::renderer
{

class TextureResources;
struct EnvironmentProxy;
struct RendererContext;

// Keeps the filtered maps of the environment of a scene, and filters them again when its texture is another one or a
// CVar changes: all in one frame, which takes longer than the others. A new color, intensity or rotation costs nothing.
//
// The irradiance has 3 bands of spherical harmonics, already multiplied by the cosine lobe and by 1 / pi, in the
// order l * (l + 1) + m, as in Filament. Evaluating them for a normal gives the luminance of a white Lambertian surface:
// a uniform environment of 1 gives 1. Negative results count as 0.
//
// CVars, read by every AddToGraph:
// - r.Environment.SpecularSize: texels per side of the specular cube, rounded down to a power of two, in [16, 1024].
//   Defaults to 256, as in Filament.
// - r.Environment.SampleCount: samples for each of its texels, in [1, 4096]. Defaults to 1024.
//
// The smallest mip has 16 texels per side, so 256 gives 5 mips.
//
// Ownership: SceneRenderer. Threads: the Render Thread.
class EnvironmentMaps
{
public:
    static constexpr std::uint32_t kMinMipSize = 16;
    static constexpr std::uint32_t kIrradianceCoefficientCount = 9;
    static constexpr nvrhi::Format kSpecularFormat = nvrhi::Format::RGBA16_FLOAT;

    // nullptr, with the reason logged, if something could not be created.
    static std::unique_ptr<EnvironmentMaps> Create(const RendererContext& context);

    EnvironmentMaps(const EnvironmentMaps&) = delete;
    EnvironmentMaps& operator=(const EnvironmentMaps&) = delete;

    // Imports the maps in the graph, always valid to read, and declares the passes that fill them if they are not those
    // of environment, until they have been recorded. constants: what the shaders need of this frame.
    //
    // Without a texture, the maps are 1 everywhere, which clears are enough for. Without environment (nullptr), or with
    // a texture that is not in textures or is not 2D, which is logged once for each one, the luminance is zero and the
    // maps stay as they are.
    EnvironmentTextures AddToGraph(rendercore::RenderGraph& graph, const EnvironmentProxy* environment,
                                   const TextureResources& textures, float exposure, EnvironmentConstants& constants);

private:
    explicit EnvironmentMaps(const RendererContext& context) noexcept;

    static std::uint32_t GetRequestedSize(); // Of r.Environment.SpecularSize, already valid.
    bool CreateSpecular(std::uint32_t size);

    // Serial of GpuTexture. The other two are not of any texture.
    static constexpr std::uint64_t kNothing = ~std::uint64_t{0};
    static constexpr std::uint64_t kUniform = 0;

    const RendererContext& m_context;
    std::unique_ptr<EnvironmentPrefilter> m_prefilter;
    nvrhi::TextureHandle m_specular; // In the ShaderResource state outside of the graph, as the next one.
    nvrhi::BufferHandle m_irradiance;
    std::uint32_t m_size = 0; // Of m_specular.
    std::uint32_t m_failedSize = 0; // Not created for lack of memory: not tried again until another one is asked for.
    std::uint32_t m_sampleCount = 0; // Of what the maps have.
    std::uint64_t m_content = kNothing; // What the maps have. Set by the function of the last pass that fills them.
    std::unordered_set<std::uint64_t> m_rejectedTextures; // Values of the ids that are already logged.
};

} // namespace reality::renderer
