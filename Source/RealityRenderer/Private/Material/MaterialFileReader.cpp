#include "Material/MaterialFileReader.h"

#include "Material/MaterialProgram.h"
#include "Material/MaterialPrograms.h"
#include "RendererLogCategories.h"
#include "Resources/MaterialSamplers.h"
#include "Resources/TextureResources.h"
#include "ShaderTypes/MaterialBlockHeader.h"
#include "ShaderTypes/MaterialTextureReference.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityRenderCore/Shaders/GeneratedShaderSource.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

namespace reality::renderer
{
namespace
{

using core::MaterialBlendMode;
using core::MaterialShaderDesc;

// Of a parameter, a texture or an option. The size of the list if there is no such name.
template <class Desc>
std::size_t FindName(const std::vector<Desc>& descriptions, std::string_view name) noexcept
{
    const auto found = std::ranges::find_if(descriptions, [&](const Desc& desc) { return desc.m_name == name; });
    return static_cast<std::size_t>(found - descriptions.begin());
}

void AddName(std::string& names, std::string_view name)
{
    names += names.empty() ? "" : ", ";
    names += name;
}

template <class T>
void Write(std::span<std::byte> block, std::uint32_t offset, const T& value)
{
    std::memcpy(block.subspan(offset, sizeof(T)).data(), &value, sizeof(T));
}

void WriteParameter(const MaterialMaster& master, std::size_t index, std::span<const float> value,
                    std::span<std::byte> block)
{
    const std::span<std::byte> bytes = MaterialFileReader::GetParameter(master, index, block);
    REALITY_ASSERT(value.size_bytes() >= bytes.size());
    std::memcpy(bytes.data(), value.data(), bytes.size());
}

// Of the shader. None if it has no formula, or if some of its parts is too far to be written: the holes of half of a
// formula would be other ones.
MaterialRayColor MakeRayColor(const MaterialMaster& master)
{
    const MaterialShaderDesc& shader = *master.shader;
    std::uint32_t factor = 0;
    std::uint32_t texture = 0;
    if (!shader.m_rayColorFactor.empty())
    {
        factor = master.layout.GetParameterOffset(FindName(shader.m_parameters, shader.m_rayColorFactor));
    }
    if (!shader.m_rayColorTexture.empty())
    {
        texture = master.layout.GetTextureOffset(FindName(shader.m_textures, shader.m_rayColorTexture));
    }
    if (std::max(factor, texture) > MaterialRayColor::kMaxOffset)
    {
        return {};
    }
    return MaterialRayColor::Make(factor, texture);
}

void LogRayColor(core::AssetId id, const MaterialMaster& master)
{
    const MaterialShaderDesc& shader = *master.shader;
    if (MakeRayColor(master).value != 0)
    {
        return;
    }
    const bool hasFormula = !shader.m_rayColorFactor.empty() || !shader.m_rayColorTexture.empty();
    if (hasFormula)
    {
        REALITY_LOG(LogRenderer, Warning,
                    "Material {:016x}: the ray color of the shader {} is beyond the byte {} of the block. The rays see it "
                    "white and without holes",
                    id.m_value, shader.m_name, MaterialRayColor::kMaxOffset);
    }
    else if (master.blendMode == MaterialBlendMode::Masked)
    {
        REALITY_LOG(LogRenderer, Warning,
                    "Material {:016x}: it is masked, and the shader {} does not give its ray color. The rays see it "
                    "without holes",
                    id.m_value, shader.m_name);
    }
}

void WriteHeader(MaterialMaster& master, float alphaCutoff, std::uint32_t shadingModel)
{
    MaterialBlockHeader header;
    header.flags = (master.blendMode == MaterialBlendMode::Masked ? MaterialBlockHeader::kFlagMasked : 0u)
        | (master.isTwoSided ? MaterialBlockHeader::kFlagTwoSided : 0u);
    header.alphaCutoff = alphaCutoff;
    header.shadingModel = shadingModel;
    header.rayColor = MakeRayColor(master);
    Write(master.block, 0, header);
}

// The parameters and textures of the file over those of the block. isGiven: by parameter, or nullptr. The names that the
// shader does not have are added to ignored.
void WriteValues(core::AssetId id, const core::MaterialView& view, const MaterialMaster& master,
                 const TextureResources& textures, std::span<std::byte> block, std::vector<bool>* isGiven,
                 std::string& ignored)
{
    const MaterialShaderDesc& shader = *master.shader;
    for (const core::MaterialParameter& parameter : view.GetParameters())
    {
        const std::string_view name = view.GetString(parameter.m_name);
        const std::size_t index = FindName(shader.m_parameters, name);
        if (index == shader.m_parameters.size() || shader.m_parameters[index].m_type != parameter.m_type)
        {
            AddName(ignored, name);
            continue;
        }
        WriteParameter(master, index, parameter.m_value, block);
        if (isGiven != nullptr)
        {
            (*isGiven)[index] = true;
        }
    }

    std::string notFlat;
    for (const core::MaterialTexture& reference : view.GetTextures())
    {
        const std::string_view name = view.GetString(reference.m_name);
        const std::size_t index = FindName(shader.m_textures, name);
        if (index == shader.m_textures.size())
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
        REALITY_ASSERT_MSG(static_cast<std::uint32_t>(texture->index) <= MaterialTextureReference::kMaxIndex,
                           "r.Bindless.MaxTextures is too large for the materials");
        Write(block, master.layout.GetTextureOffset(index),
              MaterialTextureReference::Make(
                  texture->index,
                  MaterialSamplers::GetIndex(reference.m_addressU, reference.m_addressV, reference.m_filter),
                  reference.m_texCoordSet));
    }
    if (!notFlat.empty())
    {
        REALITY_LOG(LogRenderer, Warning, "Material {:016x}: textures that are not 2D are ignored: {}", id.m_value,
                    notFlat);
    }
}

// Of Material/SurfacePasses.hlsli.
const char* GetEntryName(core::MaterialEntryPoint entryPoint) noexcept
{
    switch (entryPoint)
    {
    case core::MaterialEntryPoint::Masked:
        return "maskedPS";
    case core::MaterialEntryPoint::GBuffer:
        return "gbufferPS";
    case core::MaterialEntryPoint::Forward:
        return "forwardPS";
    }
    return "";
}

// The shader that the file brings, already in generated: ShaderLibrary remembers the failures, so its code must be there
// before anything asks for a pipeline. Or the one of the registry, without owning it. nullptr, logged, if it cannot be used.
std::shared_ptr<const MaterialShaderDesc> FindShader(core::AssetId id, const core::MaterialView& view,
                                                     const core::MaterialShaderRegistry& registry,
                                                     rendercore::GeneratedShaderSource& generated)
{
    if (!view.HasProgram())
    {
        const MaterialShaderDesc* const shader = registry.FindShader(view.GetShader());
        if (shader == nullptr)
        {
            REALITY_LOG(LogRenderer, Warning, "Material {:016x}: there is no shader '{}'. The default material is used",
                        id.m_value, view.GetShader());
        }
        return {std::shared_ptr<void>{}, shader};
    }
    std::string error;
    std::optional<core::GeneratedMaterialShader> program = core::GeneratedMaterialShader::Read(view, registry, error);
    if (!program)
    {
        REALITY_LOG(LogRenderer, Warning, "Material {:016x}: its shader cannot be used: {}. The default material is used",
                    id.m_value, error);
        return nullptr;
    }
    return MaterialFileReader::AddCode(std::move(*program), generated);
}

void LogIgnored(core::AssetId id, const std::string& ignored)
{
    if (!ignored.empty())
    {
        REALITY_LOG(LogRenderer, Warning,
                    "Material {:016x}: the shader does not have, or with another type or range: {}", id.m_value,
                    ignored);
    }
}

} // namespace

std::shared_ptr<const MaterialShaderDesc> MaterialFileReader::AddCode(core::GeneratedMaterialShader program,
                                                                     rendercore::GeneratedShaderSource& generated)
{
    for (core::MaterialEntryCode& entry : program.m_entries)
    {
        generated.Add({program.m_desc->m_shader, GetEntryName(entry.m_entryPoint), nvrhi::ShaderType::Pixel, {}},
                      std::move(entry.m_spirv));
    }
    return program.m_desc;
}

MaterialMaster MaterialFileReader::MakeMaster(const core::MaterialShaderRegistry& registry, MaterialPrograms& programs,
                                              std::shared_ptr<const MaterialShaderDesc> usedShader, bool isGenerated,
                                              const MaterialProgram* program)
{
    REALITY_ASSERT(usedShader != nullptr);
    const MaterialShaderDesc& shader = *usedShader;
    const core::ShaderBaseDesc* const base = registry.FindShaderBase(shader.m_shaderBase);
    REALITY_ASSERT(base != nullptr);
    MaterialMaster master{.shader = usedShader,
                          .layout = core::MaterialLayout(shader),
                          .program = programs.Request(program != nullptr
                                                          ? *program
                                                          : MaterialPrograms::MakeDefaultProgram(registry, shader),
                                                      isGenerated ? usedShader : nullptr),
                          .blendMode = MaterialBlendMode::Opaque,
                          .isTwoSided = false,
                          .block = {}};
    master.block.resize(master.layout.GetSize());
    WriteHeader(master, MaterialBlockHeader{}.alphaCutoff, programs.GetShadingModel(*base));
    for (std::size_t i = 0; i < shader.m_parameters.size(); ++i)
    {
        WriteParameter(master, i, shader.m_parameters[i].m_defaultValue, master.block);
    }
    return master; // A texture reference of zero is no texture.
}

std::optional<MaterialMaster> MaterialFileReader::ReadMaster(core::AssetId id, const core::MaterialView& view,
                                                             const core::MaterialShaderRegistry& registry,
                                                             MaterialPrograms& programs,
                                                             rendercore::GeneratedShaderSource& generated,
                                                             const TextureResources& textures)
{
    REALITY_ASSERT(!view.IsInstance());
    const std::shared_ptr<const MaterialShaderDesc> shader = FindShader(id, view, registry, generated);
    if (!shader)
    {
        return std::nullopt;
    }

    std::string ignored;
    MaterialProgram program = MaterialPrograms::MakeDefaultProgram(registry, *shader);
    for (const core::MaterialOption& option : view.GetOptions())
    {
        const std::string_view name = view.GetString(option.m_name);
        const std::size_t index = FindName(shader->m_options, name);
        if (index == shader->m_options.size() || option.m_value >= shader->m_options[index].m_valueCount)
        {
            AddName(ignored, name);
            continue;
        }
        program.options.Set(name, option.m_value);
    }
    MaterialMaster master = MakeMaster(registry, programs, shader, view.HasProgram(), &program);

    const core::MaterialInfo& info = view.GetInfo();
    const core::ShaderBaseDesc& base = *registry.FindShaderBase(shader->m_shaderBase);
    master.blendMode = info.m_blendMode;
    master.isTwoSided = (info.m_flags & core::MaterialInfo::kFlagTwoSided) != 0;
    if (master.blendMode == MaterialBlendMode::Blend && !base.m_canBlend)
    {
        REALITY_LOG(LogRenderer, Warning, "Material {:016x}: the shader {} cannot blend. It is drawn as opaque",
                    id.m_value, shader->m_name);
        master.blendMode = MaterialBlendMode::Opaque;
    }
    WriteHeader(master, info.m_alphaCutoff, programs.GetShadingModel(base));
    LogRayColor(id, master);
    WriteValues(id, view, master, textures, master.block, nullptr, ignored);
    LogIgnored(id, ignored);
    return master;
}

std::vector<std::byte> MaterialFileReader::ReadInstance(core::AssetId id, const core::MaterialView& view,
                                                        const core::MaterialShaderRegistry& registry,
                                                        const MaterialMaster& master, const TextureResources& textures,
                                                        std::vector<bool>& isGiven)
{
    REALITY_ASSERT(view.IsInstance());
    const core::MaterialInfo& info = view.GetInfo();
    const bool isTwoSided = (info.m_flags & core::MaterialInfo::kFlagTwoSided) != 0;
    // A master that cannot blend was already warned about.
    const core::ShaderBaseDesc& base = *registry.FindShaderBase(master.shader->m_shaderBase);
    const MaterialBlendMode blendMode = info.m_blendMode == MaterialBlendMode::Blend && !base.m_canBlend
        ? MaterialBlendMode::Opaque
        : info.m_blendMode;
    if (view.GetShader() != master.shader->m_name || blendMode != master.blendMode || isTwoSided != master.isTwoSided)
    {
        REALITY_LOG(LogRenderer, Warning,
                    "Material {:016x}: its shader, blend mode or sides are not those of its master {:016x}, which are "
                    "used. Cook it again",
                    id.m_value, view.GetParent().m_value);
    }

    std::vector<std::byte> block = master.block;
    Write(block, offsetof(MaterialBlockHeader, alphaCutoff), info.m_alphaCutoff);
    isGiven.assign(master.shader->m_parameters.size(), false);
    std::string ignored;
    WriteValues(id, view, master, textures, block, &isGiven, ignored);
    LogIgnored(id, ignored);
    return block;
}

std::size_t MaterialFileReader::FindParameter(const MaterialShaderDesc& shader, std::string_view name) noexcept
{
    return FindName(shader.m_parameters, name);
}

std::span<std::byte> MaterialFileReader::GetParameter(const MaterialMaster& master, std::size_t index,
                                                      std::span<std::byte> block)
{
    const auto size = static_cast<std::size_t>(master.shader->m_parameters[index].m_type) * sizeof(float);
    return block.subspan(master.layout.GetParameterOffset(index), size);
}

} // namespace reality::renderer
