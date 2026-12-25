#include "Environment/EnvironmentMaps.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "Resources/TextureResources.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Log/Log.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>
#include <RealityRenderCore/RDG/RenderGraph.h>
#include <RealityRenderer/Scene/EnvironmentProxy.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>

namespace reality::renderer
{
namespace
{

core::CVar<std::int32_t> CVarSpecularSize(
    "r.Environment.SpecularSize", 256,
    "Texels per side of the reflections of the sky, rounded down to a power of two, from 16 to 1024.",
                                          core::CVarFlags::None, {.m_min = 16, .m_max = 1024, .m_unit = "texels"});
core::CVar<std::int32_t> CVarSampleCount("r.Environment.SampleCount", 1024,
                                         "Samples for each texel of the reflections of the sky, from 1 to 4096.",
                                         core::CVarFlags::None, {.m_min = 1, .m_max = 4096});

constexpr std::int32_t kMaxSize = 1024;
constexpr std::int32_t kMaxSampleCount = 4096;
constexpr std::uint32_t kFaceCount = 6;

} // namespace

EnvironmentMaps::EnvironmentMaps(const RendererContext& context) noexcept
    : m_context(context)
{
}

std::unique_ptr<EnvironmentMaps> EnvironmentMaps::Create(const RendererContext& context)
{
    std::unique_ptr<EnvironmentMaps> maps(new EnvironmentMaps(context));
    maps->m_prefilter = EnvironmentPrefilter::Create(context);

    nvrhi::BufferDesc irradiance;
    irradiance.byteSize = kIrradianceCoefficientCount * sizeof(glm::vec4);
    irradiance.structStride = sizeof(glm::vec4);
    irradiance.canHaveUAVs = true;
    irradiance.debugName = "Environment.Irradiance";
    irradiance.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    maps->m_irradiance = GpuFactory::CreateBuffer(context.device, irradiance);

    if (!maps->m_prefilter || !maps->m_irradiance || !maps->CreateSpecular(GetRequestedSize()))
    {
        return nullptr;
    }
    return maps;
}

EnvironmentTextures EnvironmentMaps::AddToGraph(rendercore::RenderGraph& graph, const EnvironmentProxy* environment,
                                                const TextureResources& textures, float exposure,
                                                EnvironmentConstants& constants)
{
    using rendercore::RdgAccess;
    using rendercore::RdgLoad;

    // If there is no memory for the new size, the maps stay with the old one.
    const std::uint32_t size = GetRequestedSize();
    if (size != m_size && size != m_failedSize)
    {
        m_failedSize = CreateSpecular(size) ? 0 : size;
    }

    EnvironmentTextures maps;
    maps.specular = graph.ImportTexture("Environment.Specular", *m_specular);
    maps.irradiance = graph.ImportBuffer("Environment.Irradiance", *m_irradiance);
    const std::uint32_t mipCount = m_specular->getDesc().mipLevels;
    constants = {};
    constants.specularMaxLod = static_cast<float>(mipCount - 1);
    if (environment == nullptr)
    {
        return maps;
    }

    const GpuTexture* texture = nullptr;
    if (environment->texture != core::AssetId())
    {
        texture = textures.Find(environment->texture);
        if (texture == nullptr || texture->texture->getDesc().dimension != nvrhi::TextureDimension::Texture2D)
        {
            if (m_rejectedTextures.insert(environment->texture.m_value).second)
            {
                REALITY_LOG(LogRenderer, Error, "The texture {:016x} of the sky {}: there is no environment",
                            environment->texture.m_value, texture == nullptr ? "is not loaded" : "is not 2D");
            }
            return maps;
        }
    }
    constants.luminance = environment->color * (environment->intensity * exposure);
    constants.rotation = glm::vec2(std::cos(environment->rotation), std::sin(environment->rotation));
    constants.skyTexture = texture != nullptr ? static_cast<std::uint32_t>(texture->index) : 0u;

    if (texture == nullptr)
    {
        if (m_content != kUniform)
        {
            rendercore::RdgPassBuilder pass = graph.AddPass("Environment.Clear", rendercore::RdgPassKind::Copy);
            pass.Write(maps.specular, RdgAccess::CopyWrite, RdgLoad::Discard);
            pass.Write(maps.irradiance, RdgAccess::CopyWrite, RdgLoad::Discard);
            pass.Execute([this, maps](const rendercore::RdgPassContext& context) {
                std::array<glm::vec4, kIrradianceCoefficientCount> coefficients{};
                coefficients[0] = glm::vec4(1.0f, 1.0f, 1.0f, 0.0f);
                nvrhi::ICommandList& commands = context.GetCommandList();
                commands.clearTextureFloat(&context.GetTexture(maps.specular), nvrhi::AllSubresources,
                                           nvrhi::Color(1.0f));
                commands.writeBuffer(&context.GetBuffer(maps.irradiance), coefficients.data(), sizeof(coefficients));
                m_content = kUniform;
            });
        }
        return maps;
    }

    const auto sampleCount = static_cast<std::uint32_t>(std::clamp(CVarSampleCount.Get(), 1, kMaxSampleCount));
    if (m_content != texture->serial || m_sampleCount != sampleCount)
    {
        m_prefilter->AddPasses(graph, texture->index, texture->texture->getDesc().width, maps, m_size, mipCount,
                               sampleCount);
        // After all of those, because it reads what they write. It records no commands.
        rendercore::RdgPassBuilder pass = graph.AddPass("Environment.Filled", rendercore::RdgPassKind::Compute);
        pass.Flags(rendercore::RdgPassFlags::NeverCull);
        pass.Read(maps.specular, RdgAccess::ShaderRead);
        pass.Read(maps.irradiance, RdgAccess::ShaderRead);
        pass.Execute([this, sampleCount, serial = texture->serial](const rendercore::RdgPassContext&) {
            m_content = serial;
            m_sampleCount = sampleCount;
        });
    }
    return maps;
}

std::uint32_t EnvironmentMaps::GetRequestedSize()
{
    const std::int32_t size = std::clamp(CVarSpecularSize.Get(), static_cast<std::int32_t>(kMinMipSize), kMaxSize);
    return std::bit_floor(static_cast<std::uint32_t>(size));
}

bool EnvironmentMaps::CreateSpecular(std::uint32_t size)
{
    nvrhi::TextureDesc desc;
    desc.width = size;
    desc.height = size;
    desc.arraySize = kFaceCount;
    desc.mipLevels = static_cast<std::uint32_t>(std::bit_width(size / kMinMipSize));
    desc.format = kSpecularFormat;
    desc.dimension = nvrhi::TextureDimension::TextureCube;
    desc.isUAV = true;
    desc.debugName = "Environment.Specular";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    nvrhi::TextureHandle texture = GpuFactory::CreateTexture(m_context.device, desc);
    if (!texture)
    {
        return false;
    }
    m_specular = texture;
    m_size = size;
    m_content = kNothing;
    return true;
}

} // namespace reality::renderer
