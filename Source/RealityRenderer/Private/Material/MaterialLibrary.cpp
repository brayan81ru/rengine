#include "Material/MaterialLibrary.h"

#include "GpuScene/RangeAllocator.h"
#include "Material/MaterialMaster.h"
#include "Material/MaterialProgram.h"
#include "Material/MaterialPrograms.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"
#include "Resources/MaterialSamplers.h"
#include "Resources/TextureResources.h"
#include "ShaderTypes/MaterialBlockHeader.h"
#include "ShaderTypes/MaterialTextureReference.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityRHI/Resources/ResourceUploader.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace reality::renderer
{
namespace
{

using core::MaterialLayout;
using core::MaterialShaderDesc;

constexpr std::uint32_t kUnit = MaterialLayout::kBlockAlignment;
constexpr std::uint32_t kInitialCapacity = 2048; // Units: some 340 materials of Core_PBR.

template <class T>
void Write(std::span<std::byte> block, std::uint32_t offset, const T& value)
{
    std::memcpy(block.subspan(offset, sizeof(T)).data(), &value, sizeof(T));
}

void WriteParameter(std::span<std::byte> block, const MaterialLayout& layout, const MaterialShaderDesc& shader,
                    std::size_t index, std::span<const float> value)
{
    const auto size = static_cast<std::size_t>(shader.m_parameters[index].m_type) * sizeof(float);
    REALITY_ASSERT(value.size_bytes() >= size);
    std::memcpy(block.subspan(layout.GetParameterOffset(index), size).data(), value.data(), size);
}

// Of a parameter or a texture. The size of the list if there is no such name.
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

// With the default values of the shader and opaque.
MaterialMaster MakeMaster(const core::MaterialShaderRegistry& registry, MaterialPrograms& programs,
                          const MaterialShaderDesc& shader)
{
    const core::ShaderBaseDesc* const base = registry.FindShaderBase(shader.m_shaderBase);
    REALITY_ASSERT(base != nullptr);
    MaterialMaster master{.shader = {std::shared_ptr<void>{}, &shader}, // The registry owns it.
                          .layout = MaterialLayout(shader),
                          .program = programs.Request(MaterialPrograms::MakeDefaultProgram(registry, shader)),
                          .blendMode = core::MaterialBlendMode::Opaque,
                          .isTwoSided = false,
                          .block = {}};
    master.block.resize(master.layout.GetSize());
    MaterialBlockHeader header;
    header.shadingModel = programs.GetShadingModel(*base);
    Write(master.block, 0, header);
    for (std::size_t i = 0; i < shader.m_parameters.size(); ++i)
    {
        WriteParameter(master.block, master.layout, shader, i, shader.m_parameters[i].m_defaultValue);
    }
    return master; // A texture reference of zero is no texture.
}

MaterialMaster MakeDefaultMaterial(const core::MaterialShaderRegistry& registry, MaterialPrograms& programs,
                                   const MaterialShaderDesc& shader)
{
    using core::CorePbrMaterial;
    MaterialMaster master = MakeMaster(registry, programs, shader);
    const auto set = [&](std::string_view name, const std::array<float, 4>& value) {
        const std::size_t index = FindName(shader.m_parameters, name);
        REALITY_ASSERT_MSG(index < shader.m_parameters.size(), "Core_PBR is another shader");
        if (index < shader.m_parameters.size())
        {
            WriteParameter(master.block, master.layout, shader, index, value);
        }
    };
    set(CorePbrMaterial::kBaseColorFactor, {0.5f, 0.5f, 0.5f, 1.0f});
    set(CorePbrMaterial::kRoughnessFactor, {0.5f});
    set(CorePbrMaterial::kMetallicFactor, {0.0f});
    return master;
}

} // namespace

struct MaterialLibrary::Impl
{
    struct Material
    {
        MaterialMaster master;
        std::uint32_t block = 0; // In units.

        std::uint32_t GetUnitCount() const noexcept { return static_cast<std::uint32_t>(master.block.size() / kUnit); }
        MaterialInstance GetInstance() const noexcept
        {
            return {block, master.program, master.blendMode, master.isTwoSided};
        }
    };

    Impl(const RendererContext& usedContext, const core::MaterialShaderRegistry& usedRegistry,
         MaterialPrograms& usedPrograms)
        : context(usedContext)
        , registry(usedRegistry)
        , programs(usedPrograms)
    {
    }

    // Copies the block of the master to a place of its own, for the next Upload.
    Material Add(MaterialMaster master)
    {
        Material material{std::move(master), 0};
        const std::uint32_t count = material.GetUnitCount();
        std::optional<std::uint32_t> first = ranges.Allocate(count);
        while (!first)
        {
            ranges.Grow(ranges.GetCapacity() * 2);
            first = ranges.Allocate(count);
        }
        material.block = *first;
        const std::size_t offset = std::size_t{material.block} * kUnit;
        data.resize(std::max(data.size(), offset + material.master.block.size()));
        std::ranges::copy(material.master.block, data.begin() + static_cast<std::ptrdiff_t>(offset));
        changedBlocks.emplace(material.block, count);
        return material;
    }

    bool CreateBuffer(std::uint32_t capacity)
    {
        nvrhi::BufferDesc desc;
        desc.byteSize = std::uint64_t{capacity} * kUnit;
        desc.canHaveRawViews = true;
        desc.debugName = "Materials";
        desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
        nvrhi::BufferHandle created = GpuFactory::CreateBuffer(context.device, desc);
        if (!created)
        {
            return false;
        }
        buffer = created;
        return true;
    }

    const RendererContext& context;
    const core::MaterialShaderRegistry& registry;
    MaterialPrograms& programs;
    nvrhi::BufferHandle buffer;
    MaterialInstance defaultMaterial;
    std::unordered_map<std::uint64_t, Material> materials; // By the value of the id.
    RangeAllocator ranges{kInitialCapacity}; // In units.
    std::vector<std::byte> data; // A copy of the buffer, as far as it is used.
    std::map<std::uint32_t, std::uint32_t> changedBlocks; // Units by first unit. Not of what was released.
};

MaterialLibrary::MaterialLibrary(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

MaterialLibrary::~MaterialLibrary() = default;

std::unique_ptr<MaterialLibrary> MaterialLibrary::Create(const RendererContext& context,
                                                         const core::MaterialShaderRegistry& registry,
                                                         MaterialPrograms& programs, rhi::ResourceUploader& uploader)
{
    const MaterialShaderDesc* const shader = registry.FindShader(core::CorePbrMaterial::kShader);
    REALITY_ASSERT_MSG(registry.IsFrozen() && shader != nullptr, "The registry is not frozen or has no Core_PBR");
    if (shader == nullptr)
    {
        REALITY_LOG(LogRenderer, Error, "The registry of material shaders does not have {}",
                    core::CorePbrMaterial::kShader);
        return nullptr;
    }
    auto impl = std::make_unique<Impl>(context, registry, programs);
    impl->defaultMaterial = impl->Add(MakeDefaultMaterial(registry, programs, *shader)).GetInstance();
    REALITY_ASSERT(impl->defaultMaterial.block == 0);
    std::unique_ptr<MaterialLibrary> library(new MaterialLibrary(std::move(impl)));
    return library->m_impl->CreateBuffer(kInitialCapacity) && library->Upload(uploader) ? std::move(library) : nullptr;
}

bool MaterialLibrary::Load(core::AssetId id, const core::MaterialView& view, const TextureResources& textures)
{
    REALITY_ASSERT(id.m_value != 0 && !m_impl->materials.contains(id.m_value));
    const MaterialShaderDesc* const shader = m_impl->registry.FindShader(view.GetShader());
    if (shader == nullptr)
    {
        REALITY_LOG(LogRenderer, Warning, "Material {:016x}: there is no shader '{}'. The default material is used",
                    id.m_value, view.GetShader());
        return false;
    }

    MaterialMaster master = MakeMaster(m_impl->registry, m_impl->programs, *shader);
    const core::MaterialInfo& info = view.GetInfo();
    const core::ShaderBaseDesc& base = *m_impl->registry.FindShaderBase(shader->m_shaderBase);
    master.blendMode = info.m_blendMode;
    master.isTwoSided = (info.m_flags & core::MaterialInfo::kFlagTwoSided) != 0;
    if (master.blendMode == core::MaterialBlendMode::Blend && !base.m_canBlend)
    {
        REALITY_LOG(LogRenderer, Warning, "Material {:016x}: the shader {} cannot blend. It is drawn as opaque",
                    id.m_value, shader->m_name);
        master.blendMode = core::MaterialBlendMode::Opaque;
    }
    MaterialBlockHeader header;
    header.flags = (master.blendMode == core::MaterialBlendMode::Masked ? MaterialBlockHeader::kFlagMasked : 0u) |
                   (master.isTwoSided ? MaterialBlockHeader::kFlagTwoSided : 0u);
    header.alphaCutoff = info.m_alphaCutoff;
    header.shadingModel = m_impl->programs.GetShadingModel(base);
    Write(master.block, 0, header);

    std::string ignored;
    for (const core::MaterialParameter& parameter : view.GetParameters())
    {
        const std::string_view name = view.GetString(parameter.m_name);
        const std::size_t index = FindName(shader->m_parameters, name);
        if (index == shader->m_parameters.size() || shader->m_parameters[index].m_type != parameter.m_type)
        {
            AddName(ignored, name);
            continue;
        }
        WriteParameter(master.block, master.layout, *shader, index, parameter.m_value);
    }

    std::string notFlat;
    for (const core::MaterialTexture& reference : view.GetTextures())
    {
        const std::string_view name = view.GetString(reference.m_name);
        const std::size_t index = FindName(shader->m_textures, name);
        if (index == shader->m_textures.size())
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
        Write(master.block, master.layout.GetTextureOffset(index),
              MaterialTextureReference::Make(
                  texture->index,
                  MaterialSamplers::GetIndex(reference.m_addressU, reference.m_addressV, reference.m_filter),
                  reference.m_texCoordSet));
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
    m_impl->materials.emplace(id.m_value, m_impl->Add(std::move(master)));
    return true;
}

void MaterialLibrary::Release(core::AssetId id)
{
    const auto found = m_impl->materials.find(id.m_value);
    if (found != m_impl->materials.end())
    {
        const Impl::Material& material = found->second;
        m_impl->ranges.Free(material.block, material.GetUnitCount());
        m_impl->changedBlocks.erase(material.block); // Another one, of any size, may be there before the next Upload.
        m_impl->materials.erase(found);
    }
}

bool MaterialLibrary::Upload(rhi::ResourceUploader& uploader)
{
    Impl& impl = *m_impl;
    REALITY_ASSERT(impl.buffer != nullptr);
    if (impl.changedBlocks.empty())
    {
        return true;
    }
    // If something fails, the blocks stay for the next call.
    const std::uint64_t size = impl.buffer->getDesc().byteSize;
    if (impl.data.size() > size)
    {
        const nvrhi::BufferHandle previous = impl.buffer;
        if (!impl.CreateBuffer(impl.ranges.GetCapacity()))
        {
            return false;
        }
        if (!uploader.UploadBuffer(*impl.buffer, impl.data))
        {
            impl.buffer = previous;
            return false;
        }
    }
    else
    {
        for (const auto& [block, count] : impl.changedBlocks)
        {
            const std::size_t offset = std::size_t{block} * kUnit;
            if (!uploader.UploadBuffer(*impl.buffer,
                                       std::span<const std::byte>(impl.data).subspan(offset, std::size_t{count} * kUnit),
                                       offset))
            {
                return false;
            }
        }
    }
    impl.changedBlocks.clear();
    return true;
}

MaterialInstance MaterialLibrary::Find(core::AssetId id) const noexcept
{
    const auto found = m_impl->materials.find(id.m_value);
    return found != m_impl->materials.end() ? found->second.GetInstance() : m_impl->defaultMaterial;
}

nvrhi::IBuffer* MaterialLibrary::GetBuffer() const noexcept
{
    return m_impl->buffer.Get();
}

std::size_t MaterialLibrary::GetCount() const noexcept
{
    return m_impl->materials.size();
}

} // namespace reality::renderer
