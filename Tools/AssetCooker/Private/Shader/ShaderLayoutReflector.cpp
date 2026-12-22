#include <Shader/ShaderLayoutReflector.h>

#include <spirv-reflect/spirv_reflect.h>

#include <algorithm>
#include <cstdint>
#include <string_view>

namespace reality::cooker
{

namespace
{

std::vector<ShaderMemberLayout> ReadMembers(const SpvReflectBlockVariable& variable)
{
    std::vector<ShaderMemberLayout> members;
    for (std::uint32_t i = 0; i < variable.member_count; ++i)
    {
        const SpvReflectBlockVariable& source = variable.members[i];
        ShaderMemberLayout member;
        member.name = source.name != nullptr ? source.name : "";
        member.offset = source.offset;
        member.size = source.size;
        if (source.array.dims_count != 0)
        {
            member.arrayStride = source.array.stride;
            member.dimensions = source.array.dims_count;
            member.size = source.array.stride * source.array.dims[0];
        }
        member.members = ReadMembers(source);
        members.push_back(std::move(member));
    }
    return members;
}

// DXC names the types of its blocks "type.<name>", "type.PushConstant.<struct>" or
// "type.ConstantBuffer.<struct>". Empty for the global constants, which have no struct.
std::string NameOf(const SpvReflectTypeDescription* type)
{
    std::string_view name = type != nullptr && type->type_name != nullptr ? type->type_name : "";
    for (const std::string_view prefix : {"type.PushConstant.", "type.ConstantBuffer.", "type."})
    {
        if (name.starts_with(prefix))
        {
            name.remove_prefix(prefix.size());
            break;
        }
    }
    return name == "$Globals" ? std::string() : std::string(name);
}

void Add(std::vector<ShaderStructLayout>& layouts, std::string name, const SpvReflectBlockVariable& block,
         std::uint32_t stride)
{
    if (!name.empty() && block.member_count != 0)
    {
        layouts.push_back({std::move(name), stride, ReadMembers(block)});
    }
}

} // namespace

std::optional<std::vector<ShaderStructLayout>> ShaderLayoutReflector::Reflect(std::span<const std::byte> spirv,
                                                                              std::string& error)
{
    SpvReflectShaderModule module{};
    if (spvReflectCreateShaderModule(spirv.size(), spirv.data(), &module) != SPV_REFLECT_RESULT_SUCCESS)
    {
        error = "its interface cannot be read";
        return std::nullopt;
    }
    std::vector<ShaderStructLayout> layouts;
    for (std::uint32_t i = 0; i < module.push_constant_block_count; ++i)
    {
        const SpvReflectBlockVariable& block = module.push_constant_blocks[i];
        Add(layouts, NameOf(block.type_description), block, 0);
    }
    for (std::uint32_t i = 0; i < module.descriptor_binding_count; ++i)
    {
        const SpvReflectDescriptorBinding& binding = module.descriptor_bindings[i];
        if (binding.descriptor_type == SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER)
        {
            Add(layouts, NameOf(binding.type_description), binding.block, 0);
        }
        else if (binding.descriptor_type == SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER &&
                 binding.block.member_count == 1)
        {
            // A structured buffer: a runtime array of its element.
            const SpvReflectBlockVariable& element = binding.block.members[0];
            Add(layouts, NameOf(element.type_description), element, element.array.stride);
        }
    }
    spvReflectDestroyShaderModule(&module);
    return layouts;
}

} // namespace reality::cooker
