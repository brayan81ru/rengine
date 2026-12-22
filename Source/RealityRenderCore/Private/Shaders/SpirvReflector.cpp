#include "Shaders/SpirvReflector.h"

#include "Shaders/SpirvStructureCheck.h"

#include <RealityCore/Assert/Assert.h>

#include <spirv-reflect/spirv_reflect.h>

#include <algorithm>
#include <cstdint>
#include <tuple>
#include <vector>

namespace reality::rendercore
{

namespace
{

// The module of SPIRV-Reflect, destroyed with it.
struct Module
{
    Module() = default;
    Module(const Module&) = delete;
    Module& operator=(const Module&) = delete;
    ~Module()
    {
        if (isCreated)
        {
            spvReflectDestroyShaderModule(&reflected);
        }
    }

    SpvReflectShaderModule reflected{};
    bool isCreated = false;
};

nvrhi::ShaderType ToStage(SpvReflectShaderStageFlagBits stage) noexcept
{
    switch (stage)
    {
    case SPV_REFLECT_SHADER_STAGE_VERTEX_BIT:
        return nvrhi::ShaderType::Vertex;
    case SPV_REFLECT_SHADER_STAGE_TESSELLATION_CONTROL_BIT:
        return nvrhi::ShaderType::Hull;
    case SPV_REFLECT_SHADER_STAGE_TESSELLATION_EVALUATION_BIT:
        return nvrhi::ShaderType::Domain;
    case SPV_REFLECT_SHADER_STAGE_GEOMETRY_BIT:
        return nvrhi::ShaderType::Geometry;
    case SPV_REFLECT_SHADER_STAGE_FRAGMENT_BIT:
        return nvrhi::ShaderType::Pixel;
    case SPV_REFLECT_SHADER_STAGE_COMPUTE_BIT:
        return nvrhi::ShaderType::Compute;
    case SPV_REFLECT_SHADER_STAGE_TASK_BIT_EXT:
        return nvrhi::ShaderType::Amplification;
    case SPV_REFLECT_SHADER_STAGE_MESH_BIT_EXT:
        return nvrhi::ShaderType::Mesh;
    case SPV_REFLECT_SHADER_STAGE_RAYGEN_BIT_KHR:
        return nvrhi::ShaderType::RayGeneration;
    case SPV_REFLECT_SHADER_STAGE_ANY_HIT_BIT_KHR:
        return nvrhi::ShaderType::AnyHit;
    case SPV_REFLECT_SHADER_STAGE_CLOSEST_HIT_BIT_KHR:
        return nvrhi::ShaderType::ClosestHit;
    case SPV_REFLECT_SHADER_STAGE_MISS_BIT_KHR:
        return nvrhi::ShaderType::Miss;
    case SPV_REFLECT_SHADER_STAGE_INTERSECTION_BIT_KHR:
        return nvrhi::ShaderType::Intersection;
    case SPV_REFLECT_SHADER_STAGE_CALLABLE_BIT_KHR:
        return nvrhi::ShaderType::Callable;
    default:
        return nvrhi::ShaderType::None;
    }
}

std::optional<ShaderBindingType> ToType(const SpvReflectDescriptorBinding& binding) noexcept
{
    switch (binding.descriptor_type)
    {
    case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER:
        return ShaderBindingType::Sampler;
    case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE:
        return ShaderBindingType::Texture;
    case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_IMAGE:
        return ShaderBindingType::RwTexture;
    case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER:
        return ShaderBindingType::TypedBuffer;
    case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER:
        return ShaderBindingType::RwTypedBuffer;
    case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
    case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC:
        return ShaderBindingType::ConstantBuffer;
    case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER:
    case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC:
        // DXC decorates the contents of StructuredBuffer and ByteAddressBuffer as not writable.
        return (binding.block.decoration_flags & SPV_REFLECT_DECORATION_NON_WRITABLE) != 0
                   ? ShaderBindingType::Buffer
                   : ShaderBindingType::RwBuffer;
    case SPV_REFLECT_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR:
        return ShaderBindingType::AccelerationStructure;
    default: // Combined image samplers and input attachments.
        return std::nullopt;
    }
}

// Where the last member of the variable ends, from the start of its parent. The size of the block itself is
// rounded up, so it cannot be used.
std::uint32_t EndOf(const SpvReflectBlockVariable& variable) noexcept
{
    if (variable.member_count == 0 || variable.array.dims_count != 0)
    {
        return variable.offset + variable.size;
    }
    std::uint32_t end = 0;
    for (std::uint32_t i = 0; i < variable.member_count; ++i)
    {
        end = std::max(end, EndOf(variable.members[i]));
    }
    return variable.offset + end;
}

bool ReadBindings(const SpvReflectShaderModule& module, ShaderReflection& reflection, std::string& error)
{
    for (std::uint32_t i = 0; i < module.descriptor_binding_count; ++i)
    {
        const SpvReflectDescriptorBinding& source = module.descriptor_bindings[i];
        if (source.accessed == 0)
        {
            continue;
        }
        const std::string name = source.name != nullptr ? source.name : "";
        const std::optional<ShaderBindingType> type = ToType(source);
        if (!type)
        {
            error = "\"" + name + "\" is a combined image sampler, an input attachment or another kind of " +
                    "binding that is not supported";
            return false;
        }
        reflection.bindings.push_back({source.set, source.binding, source.count, *type, name});
    }
    std::ranges::stable_sort(reflection.bindings, [](const ShaderBinding& a, const ShaderBinding& b)
                             { return std::tie(a.set, a.binding) < std::tie(b.set, b.binding); });
    return true;
}

bool ReadPushConstants(const SpvReflectShaderModule& module, ShaderReflection& reflection, std::string& error)
{
    std::uint32_t count = 0;
    if (spvReflectEnumerateEntryPointPushConstantBlocks(&module, reflection.entry.c_str(), &count, nullptr) !=
        SPV_REFLECT_RESULT_SUCCESS)
    {
        error = "its push constants cannot be read";
        return false;
    }
    std::vector<SpvReflectBlockVariable*> blocks(count);
    if (count != 0 && spvReflectEnumerateEntryPointPushConstantBlocks(&module, reflection.entry.c_str(), &count,
                                                                      blocks.data()) != SPV_REFLECT_RESULT_SUCCESS)
    {
        error = "its push constants cannot be read";
        return false;
    }
    for (const SpvReflectBlockVariable* block : blocks)
    {
        for (std::uint32_t i = 0; i < block->member_count; ++i)
        {
            reflection.pushConstantBytes = std::max(reflection.pushConstantBytes, EndOf(block->members[i]));
        }
    }
    return true;
}

void ReadVertexInputs(const SpvReflectEntryPoint& entry, ShaderReflection& reflection)
{
    for (std::uint32_t i = 0; i < entry.input_variable_count; ++i)
    {
        const SpvReflectInterfaceVariable& input = *entry.input_variables[i];
        if ((input.decoration_flags & SPV_REFLECT_DECORATION_BUILT_IN) != 0 || input.built_in != -1)
        {
            continue;
        }
        // A matrix takes a location for each column, and an array for each element.
        std::uint32_t locations = std::max(input.numeric.matrix.column_count, 1u);
        for (std::uint32_t dim = 0; dim < input.array.dims_count; ++dim)
        {
            locations *= input.array.dims[dim];
        }
        for (std::uint32_t offset = 0; offset < locations; ++offset)
        {
            reflection.vertexInputLocations.push_back(input.location + offset);
        }
    }
    std::ranges::sort(reflection.vertexInputLocations);
}

} // namespace

std::optional<ShaderReflection> SpirvReflector::Reflect(std::span<const std::byte> spirv, std::string& error)
{
    REALITY_ASSERT_MSG(reinterpret_cast<std::uintptr_t>(spirv.data()) % alignof(std::uint32_t) == 0,
                       "SPIR-V must be aligned to 4 bytes");
    error = SpirvStructureCheck::Check(spirv);
    if (!error.empty())
    {
        return std::nullopt;
    }

    Module module;
    module.isCreated = spvReflectCreateShaderModule(spirv.size(), spirv.data(), &module.reflected) ==
                       SPV_REFLECT_RESULT_SUCCESS;
    if (!module.isCreated || module.reflected.entry_point_count != 1)
    {
        error = "it is damaged: its interface cannot be read";
        return std::nullopt;
    }

    const SpvReflectEntryPoint& entry = module.reflected.entry_points[0];
    ShaderReflection reflection;
    reflection.entry = entry.name;
    reflection.stage = ToStage(entry.shader_stage);
    if (reflection.stage == nvrhi::ShaderType::None)
    {
        error = "its stage is not supported";
        return std::nullopt;
    }
    if (!ReadBindings(module.reflected, reflection, error) ||
        !ReadPushConstants(module.reflected, reflection, error))
    {
        return std::nullopt;
    }
    if (reflection.stage == nvrhi::ShaderType::Vertex)
    {
        ReadVertexInputs(entry, reflection);
    }
    if (reflection.stage == nvrhi::ShaderType::Compute)
    {
        reflection.threadGroupSize = {entry.local_size.x, entry.local_size.y, entry.local_size.z};
    }
    return reflection;
}

} // namespace reality::rendercore
