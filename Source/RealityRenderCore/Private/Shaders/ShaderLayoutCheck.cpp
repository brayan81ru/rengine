#include "Shaders/ShaderLayoutCheck.h"

#include <RealityRenderCore/Shaders/ShaderReflection.h>

#include <cstddef>
#include <cstdint>

namespace reality::rendercore
{

namespace
{

bool IsCompatible(ShaderBindingType shader, nvrhi::ResourceType layout) noexcept
{
    using nvrhi::ResourceType;
    switch (shader)
    {
    case ShaderBindingType::ConstantBuffer:
        return layout == ResourceType::ConstantBuffer || layout == ResourceType::VolatileConstantBuffer;
    case ShaderBindingType::Sampler:
        return layout == ResourceType::Sampler;
    case ShaderBindingType::Texture:
        return layout == ResourceType::Texture_SRV;
    case ShaderBindingType::RwTexture:
        return layout == ResourceType::Texture_UAV || layout == ResourceType::SamplerFeedbackTexture_UAV;
    case ShaderBindingType::TypedBuffer:
        return layout == ResourceType::TypedBuffer_SRV;
    case ShaderBindingType::RwTypedBuffer:
        return layout == ResourceType::TypedBuffer_UAV;
    case ShaderBindingType::Buffer:
        return layout == ResourceType::StructuredBuffer_SRV || layout == ResourceType::RawBuffer_SRV;
    case ShaderBindingType::RwBuffer:
        return layout == ResourceType::StructuredBuffer_UAV || layout == ResourceType::RawBuffer_UAV;
    case ShaderBindingType::AccelerationStructure:
        return layout == ResourceType::RayTracingAccelStruct;
    }
    return false;
}

// What NVRHI adds to a slot to make the binding (getRegisterOffsetForResourceType of its Vulkan backend).
std::uint32_t OffsetOf(const nvrhi::VulkanBindingOffsets& offsets, nvrhi::ResourceType type) noexcept
{
    using nvrhi::ResourceType;
    switch (type)
    {
    case ResourceType::Texture_UAV:
    case ResourceType::TypedBuffer_UAV:
    case ResourceType::StructuredBuffer_UAV:
    case ResourceType::RawBuffer_UAV:
    case ResourceType::SamplerFeedbackTexture_UAV:
        return offsets.unorderedAccess;
    case ResourceType::ConstantBuffer:
    case ResourceType::VolatileConstantBuffer:
        return offsets.constantBuffer;
    case ResourceType::Sampler:
        return offsets.sampler;
    default:
        return offsets.shaderResource;
    }
}

bool IsVisible(nvrhi::ShaderType visibility, nvrhi::ShaderType stage) noexcept
{
    // AllGraphics has the bits of the task and mesh stages, but NVRHI turns it into
    // VK_SHADER_STAGE_ALL_GRAPHICS, which does not include them.
    if (visibility == nvrhi::ShaderType::AllGraphics &&
        (stage == nvrhi::ShaderType::Amplification || stage == nvrhi::ShaderType::Mesh))
    {
        return false;
    }
    return (visibility & stage) != nvrhi::ShaderType::None;
}

bool HasInBindless(const nvrhi::BindlessLayoutDesc& layout, const ShaderBinding& binding,
                   nvrhi::ShaderType stage) noexcept
{
    // The binding of a table is the position of its register space. Mutable tables are not used.
    return layout.layoutType == nvrhi::BindlessLayoutDesc::LayoutType::Immutable &&
           IsVisible(layout.visibility, stage) && binding.binding < layout.registerSpaces.size() &&
           IsCompatible(binding.type, layout.registerSpaces[binding.binding].type) &&
           binding.count <= layout.maxCapacity;
}

bool HasInRegular(const nvrhi::BindingLayoutDesc& layout, const ShaderBinding& binding,
                  nvrhi::ShaderType stage) noexcept
{
    if (!IsVisible(layout.visibility, stage) || binding.count == ShaderBinding::kUnbounded)
    {
        return false;
    }
    for (const nvrhi::BindingLayoutItem& item : layout.bindings)
    {
        if (item.type != nvrhi::ResourceType::PushConstants &&
            OffsetOf(layout.bindingOffsets, item.type) + item.slot == binding.binding &&
            IsCompatible(binding.type, item.type) && binding.count <= item.getArraySize())
        {
            return true;
        }
    }
    return false;
}

bool HasPushConstants(const nvrhi::BindingLayoutDesc& layout, std::uint32_t bytes,
                      nvrhi::ShaderType stage) noexcept
{
    if (!IsVisible(layout.visibility, stage))
    {
        return false;
    }
    for (const nvrhi::BindingLayoutItem& item : layout.bindings)
    {
        if (item.type == nvrhi::ResourceType::PushConstants && item.size >= bytes)
        {
            return true;
        }
    }
    return false;
}

void AddLine(std::string& problems, const std::string& line)
{
    if (!problems.empty())
    {
        problems += '\n';
    }
    problems += line;
}

} // namespace

std::string ShaderLayoutCheck::Check(const ShaderReflection& shader, const nvrhi::BindingLayoutVector& layouts)
{
    std::string problems;
    bool hasPushConstants = shader.pushConstantBytes == 0;
    for (std::size_t set = 0; set < layouts.size(); ++set)
    {
        if (!layouts[set])
        {
            AddLine(problems, "the layout of set " + std::to_string(set) + " is null");
            continue;
        }
        const nvrhi::BindingLayoutDesc* desc = layouts[set]->getDesc();
        if (desc == nullptr)
        {
            continue;
        }
        if (desc->registerSpaceIsDescriptorSet)
        {
            AddLine(problems, "the layout of set " + std::to_string(set) +
                                  " has registerSpaceIsDescriptorSet, which is not supported");
        }
        hasPushConstants = hasPushConstants || HasPushConstants(*desc, shader.pushConstantBytes, shader.stage);
    }

    for (const ShaderBinding& binding : shader.bindings)
    {
        bool isFound = false;
        if (binding.set < layouts.size() && layouts[binding.set])
        {
            const nvrhi::BindlessLayoutDesc* bindless = layouts[binding.set]->getBindlessDesc();
            isFound = bindless != nullptr
                          ? HasInBindless(*bindless, binding, shader.stage)
                          : HasInRegular(*layouts[binding.set]->getDesc(), binding, shader.stage);
        }
        if (!isFound)
        {
            AddLine(problems, "\"" + binding.name + "\" (set " + std::to_string(binding.set) + ", binding " +
                                  std::to_string(binding.binding) +
                                  "): the layouts have no binding of its type, visible to the stage and " +
                                  "with enough elements");
        }
    }

    if (!hasPushConstants)
    {
        AddLine(problems, "push constants: the layouts do not have " + std::to_string(shader.pushConstantBytes) +
                              " bytes visible to the stage");
    }
    return problems;
}

} // namespace reality::rendercore
