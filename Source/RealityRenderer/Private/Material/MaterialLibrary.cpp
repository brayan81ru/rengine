#include "Material/MaterialLibrary.h"

#include "GpuScene/RangeAllocator.h"
#include "Material/MaterialFileReader.h"
#include "Material/MaterialMaster.h"
#include "Material/MaterialPrograms.h"
#include "RendererContext.h"
#include "RendererLogCategories.h"
#include "Resources/GpuFactory.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityRHI/Resources/ResourceUploader.h>
#include <RealityRenderer/Scene/MaterialParameterChange.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <set>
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
using core::MaterialParameterDesc;
using core::MaterialShaderDesc;

constexpr std::uint32_t kUnit = MaterialLayout::kBlockAlignment;
constexpr std::uint32_t kInitialCapacity = 2048; // Units: some 340 materials of Core_PBR.

MaterialMaster MakeDefaultMaterial(const core::MaterialShaderRegistry& registry, MaterialPrograms& programs,
                                   const MaterialShaderDesc& shader)
{
    using core::CorePbrMaterial;
    MaterialMaster master =
        MaterialFileReader::MakeMaster(registry, programs, {std::shared_ptr<void>{}, &shader}); // The registry owns it.
    const auto set = [&](std::string_view name, const std::array<float, 4>& value) {
        const std::size_t index = MaterialFileReader::FindParameter(shader, name);
        REALITY_ASSERT_MSG(index < shader.m_parameters.size(), "Core_PBR is another shader");
        if (index < shader.m_parameters.size())
        {
            const std::span<std::byte> bytes = MaterialFileReader::GetParameter(master, index, master.block);
            std::memcpy(bytes.data(), value.data(), bytes.size());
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
        std::shared_ptr<const MaterialMaster> master; // Its own, or the one of its parent.
        core::AssetId parent; // Zero in a master.
        std::vector<std::byte> fileBlock; // Of an instance: what its files say. A master has MaterialMaster::block.
        std::vector<bool> isGiven; // Of an instance, by parameter: its own file has it.
        std::vector<bool> isChanged; // By parameter: changed while running.
        std::vector<core::AssetId> instances; // Of a master.
        std::set<std::string> unknownParameters; // Already logged.
        std::uint32_t block = 0; // In units.

        std::uint32_t GetUnitCount() const noexcept { return static_cast<std::uint32_t>(master->block.size() / kUnit); }
        MaterialInstance GetInstance() const noexcept
        {
            return {block, master->program, master->blendMode, master->isTwoSided};
        }
        bool IsFollowing(std::size_t parameter) const // The value of its master.
        {
            return parent != core::AssetId{} && !isGiven[parameter] && !isChanged[parameter];
        }
    };

    Impl(const RendererContext& usedContext, const core::MaterialShaderRegistry& usedRegistry,
         MaterialPrograms& usedPrograms, rendercore::GeneratedShaderSource& usedGenerated)
        : context(usedContext)
        , registry(usedRegistry)
        , programs(usedPrograms)
        , generated(usedGenerated)
    {
    }

    // Gives a place to its block, with those contents, for the next Upload.
    void Place(Material& material, std::span<const std::byte> contents)
    {
        const std::uint32_t count = material.GetUnitCount();
        std::optional<std::uint32_t> first = ranges.Allocate(count);
        while (!first)
        {
            ranges.Grow(ranges.GetCapacity() * 2);
            first = ranges.Allocate(count);
        }
        material.block = *first;
        const std::size_t offset = std::size_t{material.block} * kUnit;
        data.resize(std::max(data.size(), offset + contents.size()));
        std::ranges::copy(contents, data.begin() + static_cast<std::ptrdiff_t>(offset));
        changedBlocks.emplace(material.block, count);
    }

    void FreeBlock(const Material& material)
    {
        ranges.Free(material.block, material.GetUnitCount());
        changedBlocks.erase(material.block); // Another one, of any size, may be there before the next Upload.
    }

    void DropPrevious(core::AssetId id)
    {
        if (const auto found = previous.find(id.m_value); found != previous.end())
        {
            FreeBlock(found->second);
            previous.erase(found);
        }
    }

    // Without waiting for FinishReplacements, so that the next blocks can use its place.
    void DropPreviousIfReady(core::AssetId id)
    {
        if (!programs.IsPending(materials.at(id.m_value).master->program))
        {
            DropPrevious(id);
        }
    }

    // The one that is still drawn, if it has the parameter: the game may change it in every frame.
    void SetPreviousValue(core::AssetId id, const MaterialParameterDesc& parameter, std::span<const std::byte> value)
    {
        const auto found = previous.find(id.m_value);
        if (found == previous.end())
        {
            return;
        }
        const MaterialShaderDesc& shader = *found->second.master->shader;
        const std::size_t index = MaterialFileReader::FindParameter(shader, parameter.m_name);
        if (index < shader.m_parameters.size() && shader.m_parameters[index].m_type == parameter.m_type)
        {
            maskVersion += found->second.master->blendMode == core::MaterialBlendMode::Masked ? 1u : 0u;
            SetValue(found->second, index, value);
        }
    }

    // As it is now, in data. Until the next Place.
    std::span<std::byte> GetBlock(const Material& material)
    {
        return std::span(data).subspan(std::size_t{material.block} * kUnit, material.master->block.size());
    }

    Material* FindMaterial(core::AssetId id)
    {
        const auto found = materials.find(id.m_value);
        return found != materials.end() ? &found->second : nullptr;
    }

    void SetValue(const Material& material, std::size_t parameter, std::span<const std::byte> value)
    {
        const std::span<std::byte> bytes =
            MaterialFileReader::GetParameter(*material.master, parameter, GetBlock(material));
        if (!std::ranges::equal(bytes, value))
        {
            std::ranges::copy(value, bytes.begin());
            changedBlocks.emplace(material.block, material.GetUnitCount());
        }
    }

    // What the parameter is without a change of its own.
    std::vector<std::byte> GetUnchangedValue(const Material& material, std::size_t parameter)
    {
        std::span<std::byte> bytes;
        const Material* const parent = material.IsFollowing(parameter) ? FindMaterial(material.parent) : nullptr;
        if (parent != nullptr)
        {
            bytes = MaterialFileReader::GetParameter(*parent->master, parameter, GetBlock(*parent));
            return {bytes.begin(), bytes.end()};
        }
        std::vector<std::byte> block =
            material.parent != core::AssetId{} ? material.fileBlock : material.master->block;
        bytes = MaterialFileReader::GetParameter(*material.master, parameter, block);
        return {bytes.begin(), bytes.end()};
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
    rendercore::GeneratedShaderSource& generated;
    nvrhi::BufferHandle buffer;
    MaterialInstance defaultMaterial;
    std::unordered_map<std::uint64_t, Material> materials; // By the value of the id.
    std::unordered_map<std::uint64_t, Material> previous; // Still drawn instead of those: see BeginReplacement.
    RangeAllocator ranges{kInitialCapacity}; // In units.
    std::vector<std::byte> data; // A copy of the buffer, as far as it is used.
    std::uint32_t maskVersion = 0; // See GetMaskVersion.
    std::map<std::uint32_t, std::uint32_t> changedBlocks; // Units by first unit. Not of what was released.
};

MaterialLibrary::MaterialLibrary(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

MaterialLibrary::~MaterialLibrary() = default;

std::unique_ptr<MaterialLibrary> MaterialLibrary::Create(const RendererContext& context,
                                                         const core::MaterialShaderRegistry& registry,
                                                         MaterialPrograms& programs,
                                                         rendercore::GeneratedShaderSource& generated,
                                                         rhi::ResourceUploader& uploader)
{
    const MaterialShaderDesc* const shader = registry.FindShader(core::CorePbrMaterial::kShader);
    REALITY_ASSERT_MSG(registry.IsFrozen() && shader != nullptr, "The registry is not frozen or has no Core_PBR");
    if (shader == nullptr)
    {
        REALITY_LOG(LogRenderer, Error, "The registry of material shaders does not have {}",
                    core::CorePbrMaterial::kShader);
        return nullptr;
    }
    auto impl = std::make_unique<Impl>(context, registry, programs, generated);
    Impl::Material material;
    material.master = std::make_shared<const MaterialMaster>(MakeDefaultMaterial(registry, programs, *shader));
    impl->Place(material, material.master->block);
    impl->defaultMaterial = material.GetInstance();
    REALITY_ASSERT(impl->defaultMaterial.block == 0);
    std::unique_ptr<MaterialLibrary> library(new MaterialLibrary(std::move(impl)));
    return library->m_impl->CreateBuffer(kInitialCapacity) && library->Upload(uploader) ? std::move(library) : nullptr;
}

bool MaterialLibrary::Load(core::AssetId id, const core::MaterialView& view, const TextureResources& textures)
{
    REALITY_ASSERT(id.m_value != 0 && !m_impl->materials.contains(id.m_value));
    Impl& impl = *m_impl;
    Impl::Material material;
    if (!view.IsInstance())
    {
        std::optional<MaterialMaster> master =
            MaterialFileReader::ReadMaster(id, view, impl.registry, impl.programs, impl.generated, textures);
        if (!master)
        {
            return false;
        }
        material.master = std::make_shared<const MaterialMaster>(std::move(*master));
        material.isChanged.assign(material.master->shader->m_parameters.size(), false);
        impl.Place(material, material.master->block);
        impl.materials.emplace(id.m_value, std::move(material));
        impl.DropPreviousIfReady(id);
        return true;
    }

    const core::AssetId parentId = view.GetParent();
    Impl::Material* const parent = impl.FindMaterial(parentId);
    if (parent == nullptr || parent->parent != core::AssetId{})
    {
        REALITY_LOG(LogRenderer, Warning, "Material {:016x}: its parent {:016x} {}. The default material is used",
                    id.m_value, parentId.m_value, parent == nullptr ? "is not loaded" : "is not a master");
        return false;
    }
    material.master = parent->master;
    material.parent = parentId;
    material.fileBlock =
        MaterialFileReader::ReadInstance(id, view, impl.registry, *material.master, textures, material.isGiven);
    material.isChanged.assign(material.isGiven.size(), false);
    // The master may have changed since it was loaded.
    std::vector<std::byte> block = material.fileBlock;
    for (std::size_t i = 0; i < material.isGiven.size(); ++i)
    {
        if (!material.isGiven[i])
        {
            std::ranges::copy(MaterialFileReader::GetParameter(*material.master, i, impl.GetBlock(*parent)),
                              MaterialFileReader::GetParameter(*material.master, i, block).begin());
        }
    }
    impl.Place(material, block);
    parent->instances.push_back(id);
    impl.materials.emplace(id.m_value, std::move(material));
    impl.DropPreviousIfReady(id);
    return true;
}

void MaterialLibrary::ChangeParameter(const MaterialParameterChange& change)
{
    Impl& impl = *m_impl;
    Impl::Material* const material = impl.FindMaterial(change.material);
    if (material == nullptr)
    {
        return; // Its load failed, which was logged then.
    }
    const MaterialShaderDesc& shader = *material->master->shader;
    const std::size_t index = MaterialFileReader::FindParameter(shader, change.name);
    if (index == shader.m_parameters.size() || (!change.isReset && shader.m_parameters[index].m_type != change.type))
    {
        if (material->unknownParameters.insert(change.name).second)
        {
            REALITY_LOG(LogRenderer, Warning,
                        "Material {:016x}: the parameter {} cannot be changed: the shader {} does not have it, or with "
                        "another type",
                        change.material.m_value, change.name, shader.m_name);
        }
        return;
    }

    impl.maskVersion += material->GetInstance().blendMode == core::MaterialBlendMode::Masked ? 1u : 0u;
    material->isChanged[index] = !change.isReset;
    std::vector<std::byte> value;
    if (change.isReset)
    {
        value = impl.GetUnchangedValue(*material, index);
    }
    else
    {
        const std::span<const std::byte> bytes = std::as_bytes(std::span(change.value))
                                                     .first(static_cast<std::size_t>(change.type) * sizeof(float));
        value.assign(bytes.begin(), bytes.end());
    }
    impl.SetValue(*material, index, value);
    impl.SetPreviousValue(change.material, shader.m_parameters[index], value);
    for (const core::AssetId id : material->instances)
    {
        const Impl::Material* const instance = impl.FindMaterial(id);
        if (instance != nullptr && instance->IsFollowing(index))
        {
            impl.SetValue(*instance, index, value);
            impl.SetPreviousValue(id, shader.m_parameters[index], value);
        }
    }
}

std::uint32_t MaterialLibrary::GetMaskVersion() const noexcept
{
    return m_impl->maskVersion;
}

void MaterialLibrary::Release(core::AssetId id)
{
    m_impl->DropPrevious(id);
    const Impl::Material* const material = m_impl->FindMaterial(id);
    if (material == nullptr)
    {
        return;
    }
    REALITY_ASSERT_MSG(material->instances.empty(), "A master is released before its instances");
    if (Impl::Material* const parent = m_impl->FindMaterial(material->parent))
    {
        std::erase(parent->instances, id);
    }
    m_impl->FreeBlock(*material);
    m_impl->materials.erase(id.m_value);
}

void MaterialLibrary::BeginReplacement(core::AssetId id)
{
    Impl::Material* const material = m_impl->FindMaterial(id);
    // One that never was drawn is no better than the fallback, and the one before it, if there is one, stays.
    if (material == nullptr || m_impl->programs.IsPending(material->master->program))
    {
        auto kept = m_impl->previous.extract(id.m_value);
        Release(id);
        m_impl->previous.insert(std::move(kept));
        return;
    }
    REALITY_ASSERT_MSG(material->instances.empty(), "A master is replaced before its instances");
    if (Impl::Material* const parent = m_impl->FindMaterial(material->parent))
    {
        std::erase(parent->instances, id);
    }
    // Its pipelines may have been finished after the last FinishReplacements.
    m_impl->DropPrevious(id);
    m_impl->previous.emplace(id.m_value, std::move(*material));
    m_impl->materials.erase(id.m_value);
}

bool MaterialLibrary::FinishReplacements()
{
    const std::size_t count = m_impl->previous.size();
    std::erase_if(m_impl->previous, [this](const auto& entry) {
        const Impl::Material* const material = m_impl->FindMaterial(core::AssetId{entry.first});
        const bool isWaiting = material != nullptr && m_impl->programs.IsPending(material->master->program);
        if (!isWaiting)
        {
            m_impl->FreeBlock(entry.second);
        }
        return !isWaiting;
    });
    return m_impl->previous.size() != count;
}

bool MaterialLibrary::IsReplacing() const noexcept
{
    return !m_impl->previous.empty();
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
    if (const auto previous = m_impl->previous.find(id.m_value); previous != m_impl->previous.end())
    {
        return previous->second.GetInstance();
    }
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
