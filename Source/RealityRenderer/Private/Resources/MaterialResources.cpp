#include "Resources/MaterialResources.h"

#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "Resources/MaterialSamplers.h"
#include "Resources/TextureResources.h"
#include "ShaderTypes/MaterialTextureSlot.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Log/Log.h>
#include <RealityRHI/Resources/ResourceUploader.h>
#include <ShaderLayouts/GBuffer/Mesh.h>

#include <algorithm>
#include <span>
#include <string>
#include <string_view>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::GBuffer::Mesh::MaterialData::Matches<MaterialData>());

constexpr std::uint32_t kInitialCapacity = 256;

constexpr auto kSlotCount = static_cast<std::uint32_t>(MaterialTextureSlot::Count);
static_assert(kSlotCount * MaterialData::kSamplerBits <= MaterialData::kTexCoordSetShift);
static_assert(MaterialData::kTexCoordSetShift + kSlotCount <= 32);

MaterialData MakeDefaultMaterial() noexcept
{
    MaterialData data;
    data.baseColorFactor = glm::vec4(0.5f, 0.5f, 0.5f, 1.0f);
    data.roughnessFactor = 0.5f;
    data.metallicFactor = 0.0f;
    return data;
}

// Where the values of a parameter go. Empty if the shader does not have it, or it is of another type.
std::span<float> FindParameter(MaterialData& data, std::string_view name, core::MaterialParameterType type) noexcept
{
    using core::CorePbrMaterial;
    using core::MaterialParameterType;
    if (type == MaterialParameterType::Float4 && name == CorePbrMaterial::kBaseColorFactor)
    {
        return {&data.baseColorFactor.x, 4};
    }
    if (type == MaterialParameterType::Float3 && name == CorePbrMaterial::kEmissiveFactor)
    {
        return {&data.emissiveFactor.x, 3};
    }
    if (type != MaterialParameterType::Float)
    {
        return {};
    }
    if (name == CorePbrMaterial::kMetallicFactor)
    {
        return {&data.metallicFactor, 1};
    }
    if (name == CorePbrMaterial::kRoughnessFactor)
    {
        return {&data.roughnessFactor, 1};
    }
    if (name == CorePbrMaterial::kNormalScale)
    {
        return {&data.normalScale, 1};
    }
    if (name == CorePbrMaterial::kOcclusionStrength)
    {
        return {&data.occlusionStrength, 1};
    }
    return {};
}

// Count if the shader does not have it.
MaterialTextureSlot FindSlot(std::string_view name) noexcept
{
    using core::CorePbrMaterial;
    if (name == CorePbrMaterial::kBaseColorTexture)
    {
        return MaterialTextureSlot::BaseColor;
    }
    if (name == CorePbrMaterial::kMetallicRoughnessTexture)
    {
        return MaterialTextureSlot::MetallicRoughness;
    }
    if (name == CorePbrMaterial::kNormalTexture)
    {
        return MaterialTextureSlot::Normal;
    }
    if (name == CorePbrMaterial::kOcclusionTexture)
    {
        return MaterialTextureSlot::Occlusion;
    }
    return name == CorePbrMaterial::kEmissiveTexture ? MaterialTextureSlot::Emissive : MaterialTextureSlot::Count;
}

void SetTexture(MaterialData& data, MaterialTextureSlot slot, rhi::BindlessTextureIndex index) noexcept
{
    const auto value = static_cast<std::uint32_t>(index);
    switch (slot)
    {
    case MaterialTextureSlot::BaseColor:
        data.baseColorTexture = value;
        break;
    case MaterialTextureSlot::MetallicRoughness:
        data.metallicRoughnessTexture = value;
        break;
    case MaterialTextureSlot::Normal:
        data.normalTexture = value;
        break;
    case MaterialTextureSlot::Occlusion:
        data.occlusionTexture = value;
        break;
    case MaterialTextureSlot::Emissive:
        data.emissiveTexture = value;
        break;
    case MaterialTextureSlot::Count:
        break;
    }
}

void AddName(std::string& names, std::string_view name)
{
    names += names.empty() ? "" : ", ";
    names += name;
}

} // namespace

MaterialResources::MaterialResources(const RendererContext& context) noexcept
    : m_context(context)
{
    m_data.push_back(MakeDefaultMaterial());
}

bool MaterialResources::Create(rhi::ResourceUploader& uploader)
{
    return CreateBuffer(kInitialCapacity) && uploader.UploadBuffer(*m_buffer, std::as_bytes(std::span(m_data)));
}

bool MaterialResources::Load(core::AssetId id, const core::MaterialView& view, const TextureResources& textures)
{
    REALITY_ASSERT(id.m_value != 0 && !m_materials.contains(id.m_value));
    if (view.GetShader() != core::CorePbrMaterial::kShader)
    {
        REALITY_LOG(LogRenderer, Warning, "Material {:016x}: there is no shader '{}'. The default material is used",
                    id.m_value, view.GetShader());
        return false;
    }

    const core::MaterialInfo& info = view.GetInfo();
    MaterialData data;
    data.alphaCutoff = info.m_alphaCutoff;
    GpuMaterial material;
    material.blendMode = info.m_blendMode;
    material.isTwoSided = (info.m_flags & core::MaterialInfo::kFlagTwoSided) != 0;
    data.flags = (material.blendMode == core::MaterialBlendMode::Masked ? MaterialData::kFlagMasked : 0u)
        | (material.isTwoSided ? MaterialData::kFlagTwoSided : 0u);

    std::string ignored;
    for (const core::MaterialParameter& parameter : view.GetParameters())
    {
        const std::string_view name = view.GetString(parameter.m_name);
        const std::span<float> values = FindParameter(data, name, parameter.m_type);
        if (values.empty())
        {
            AddName(ignored, name);
        }
        std::copy_n(parameter.m_value, values.size(), values.begin());
    }

    std::string notFlat;
    for (const core::MaterialTexture& reference : view.GetTextures())
    {
        const std::string_view name = view.GetString(reference.m_name);
        const MaterialTextureSlot slot = FindSlot(name);
        if (slot == MaterialTextureSlot::Count)
        {
            AddName(ignored, name);
            continue;
        }
        const GpuTexture* const texture = textures.Find(reference.m_texture);
        if (texture == nullptr)
        {
            continue; // Its load failed, which was logged then.
        }
        if (texture->texture->getDesc().dimension != nvrhi::TextureDimension::Texture2D)
        {
            AddName(notFlat, name);
            continue;
        }
        SetTexture(data, slot, texture->index);
        const auto place = static_cast<std::uint32_t>(slot);
        data.samplers |= MaterialSamplers::GetIndex(reference.m_addressU, reference.m_addressV, reference.m_filter)
            << (place * MaterialData::kSamplerBits);
        data.samplers |= std::uint32_t{reference.m_texCoordSet} << (MaterialData::kTexCoordSetShift + place);
    }

    if (!ignored.empty())
    {
        REALITY_LOG(LogRenderer, Warning, "Material {:016x}: the shader does not have, or with another type: {}",
                    id.m_value, ignored);
    }
    if (!notFlat.empty())
    {
        REALITY_LOG(LogRenderer, Warning, "Material {:016x}: textures that are not 2D are ignored: {}", id.m_value,
                    notFlat);
    }
    if (material.blendMode == core::MaterialBlendMode::Blend)
    {
        REALITY_LOG(LogRenderer, Warning, "Material {:016x}: it blends, which is not drawn yet", id.m_value);
    }

    bool isChanged = false;
    if (m_freeIndices.empty())
    {
        material.index = static_cast<std::uint32_t>(m_data.size());
        m_data.push_back(data);
    }
    else
    {
        material.index = m_freeIndices.back();
        m_freeIndices.pop_back();
        m_data[material.index] = data;
        // Only an index used before can be there already.
        isChanged = std::ranges::find(m_changedIndices, material.index) != m_changedIndices.end();
    }
    if (!isChanged)
    {
        m_changedIndices.push_back(material.index);
    }
    m_materials.emplace(id.m_value, material);
    return true;
}

void MaterialResources::Release(core::AssetId id)
{
    const auto found = m_materials.find(id.m_value);
    if (found != m_materials.end())
    {
        m_freeIndices.push_back(found->second.index);
        m_materials.erase(found);
    }
}

bool MaterialResources::Upload(rhi::ResourceUploader& uploader)
{
    REALITY_ASSERT(m_buffer != nullptr);
    if (m_changedIndices.empty())
    {
        return true;
    }
    // If something fails, the indices stay for the next call.
    const std::uint64_t capacity = m_buffer->getDesc().byteSize / sizeof(MaterialData);
    if (m_data.size() > capacity)
    {
        std::uint64_t newCapacity = capacity;
        while (newCapacity < m_data.size())
        {
            newCapacity *= 2;
        }
        const nvrhi::BufferHandle previous = m_buffer;
        if (!CreateBuffer(static_cast<std::uint32_t>(newCapacity)))
        {
            return false;
        }
        if (!uploader.UploadBuffer(*m_buffer, std::as_bytes(std::span(m_data))))
        {
            m_buffer = previous;
            return false;
        }
    }
    else
    {
        for (const std::uint32_t index : m_changedIndices)
        {
            if (!uploader.UploadBuffer(*m_buffer, std::as_bytes(std::span(&m_data[index], 1)),
                                       std::uint64_t{index} * sizeof(MaterialData)))
            {
                return false;
            }
        }
    }
    m_changedIndices.clear();
    return true;
}

GpuMaterial MaterialResources::Find(core::AssetId id) const noexcept
{
    const auto found = m_materials.find(id.m_value);
    return found != m_materials.end() ? found->second : GpuMaterial{};
}

bool MaterialResources::CreateBuffer(std::uint32_t capacity)
{
    nvrhi::BufferDesc desc;
    desc.byteSize = std::uint64_t{capacity} * sizeof(MaterialData);
    desc.structStride = sizeof(MaterialData);
    desc.debugName = "Materials";
    desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    nvrhi::BufferHandle buffer = GpuFactory::CreateBuffer(m_context.device, desc);
    if (!buffer)
    {
        return false;
    }
    m_buffer = buffer;
    return true;
}

} // namespace reality::renderer
