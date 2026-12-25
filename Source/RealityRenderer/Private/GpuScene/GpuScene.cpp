#include "GpuScene/GpuScene.h"

#include "GpuScene/MeshTables.h"
#include "GpuScene/ProxyMaterials.h"
#include "Material/MaterialLibrary.h"
#include "RendererContext.h"
#include "Resources/SceneResources.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityRenderer/Scene/RelativeScene.h>
#include <RealityRenderer/Scene/SceneProxy.h>
#include <ShaderLayouts/GBuffer/Mesh.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>

namespace reality::renderer
{
namespace
{

static_assert(shaderlayout::GBuffer::Mesh::GpuInstanceData::Matches<GpuInstanceData>());
static_assert(shaderlayout::GBuffer::Mesh::GpuPreviousTransform::Matches<GpuPreviousTransform>());

// Elements at the start: the buffers double when they are full.
constexpr std::uint32_t kInitialInstanceCapacity = 1024;
constexpr std::uint32_t kInitialDrawCapacity = 4096;
constexpr std::uint32_t kInitialBatchCapacity = 1024;

template <class T>
std::span<const T> GetElements(const PersistentBuffer& buffer) noexcept
{
    const std::span<const std::byte> data = buffer.GetData();
    return {reinterpret_cast<const T*>(data.data()), data.size() / sizeof(T)};
}

template <class T>
void WriteElement(PersistentBuffer& buffer, std::uint32_t index, const T& element)
{
    buffer.Write(index, std::as_bytes(std::span(&element, 1)));
}

std::uint32_t Allocate(RangeAllocator& ranges, std::uint32_t count)
{
    std::optional<std::uint32_t> first = ranges.Allocate(count);
    while (!first)
    {
        ranges.Grow(ranges.GetCapacity() * 2);
        first = ranges.Allocate(count);
    }
    return *first;
}

bool HasSameMaterials(const SceneProxy& scene, const MeshProxy& proxy, std::span<const core::AssetId> materials)
{
    if (proxy.materialCount != materials.size())
    {
        return false;
    }
    for (std::uint32_t slot = 0; slot < proxy.materialCount; ++slot)
    {
        if (ProxyMaterials::Get(scene, proxy, slot).m_value != materials[slot].m_value)
        {
            return false;
        }
    }
    return true;
}

// Without what comes from the mesh and the draws.
void SetTransform(const MeshInstance& mesh, const core::Aabb& localBounds, GpuInstanceData& data) noexcept
{
    const glm::mat4& matrix = mesh.localToRelative;
    const glm::vec3 x(matrix[0]);
    const glm::vec3 y(matrix[1]);
    const glm::vec3 z(matrix[2]);
    // Columns of the matrix of cofactors.
    glm::mat3 cofactors(glm::cross(y, z), glm::cross(z, x), glm::cross(x, y));
    float largest = 0.0f;
    for (int column = 0; column < 3; ++column)
    {
        for (int row = 0; row < 3; ++row)
        {
            largest = std::max(largest, std::abs(cofactors[column][row]));
        }
    }
    if (largest > 0.0f)
    {
        cofactors /= largest; // Any positive factor is valid, and the shader squares them.
    }
    for (int row = 0; row < 3; ++row)
    {
        data.localToWorld[row] = glm::vec4(matrix[0][row], matrix[1][row], matrix[2][row], 0.0f);
        data.normalToWorld[row] = glm::vec4(cofactors[0][row], cofactors[1][row], cofactors[2][row], 0.0f);
    }
    data.boundsCenter = localBounds.GetCenter();
    data.boundsExtents = localBounds.GetExtents();
    data.orientation = mesh.isMirrored ? -1.0f : 1.0f;
    data.maxScale = std::max({glm::length(x), glm::length(y), glm::length(z)});
}

// Which of the two, or none. hasOpaque: what blends casts no shadow.
std::uint32_t GetCasterFlags(const MeshProxy& proxy, bool hasOpaque) noexcept
{
    if (!proxy.isCastingShadows || !hasOpaque)
    {
        return 0;
    }
    return GpuInstanceData::kFlagCaster
        | (proxy.isMovable ? GpuInstanceData::kFlagMovableCaster : GpuInstanceData::kFlagStaticCaster);
}

} // namespace

GpuScene::GpuScene(const RendererContext& context)
    : m_context(context)
    , m_slots(kInitialInstanceCapacity)
    , m_drawRanges(kInitialDrawCapacity)
{
}

std::unique_ptr<GpuScene> GpuScene::Create(const RendererContext& context)
{
    std::unique_ptr<GpuScene> scene(new GpuScene(context));
    const auto create = [&scene](const char* name, std::size_t stride, std::uint32_t capacity) {
        return PersistentBuffer::Create(scene->m_context, name, static_cast<std::uint32_t>(stride), capacity);
    };
    scene->m_instances = create("Scene instances", sizeof(GpuInstanceData), kInitialInstanceCapacity);
    scene->m_translations = create("Scene translations", sizeof(glm::vec4), kInitialInstanceCapacity);
    scene->m_draws = create("Scene draws", sizeof(InstanceDrawData), kInitialDrawCapacity);
    scene->m_commandIndices = create("Scene command indices", sizeof(std::uint32_t), kInitialBatchCapacity);
    scene->m_previousTransforms =
        create("Scene previous transforms", sizeof(GpuPreviousTransform), kInitialInstanceCapacity);
    const bool isReady = scene->m_instances && scene->m_translations && scene->m_draws && scene->m_commandIndices
        && scene->m_previousTransforms;
    return isReady ? std::move(scene) : nullptr;
}

void GpuScene::AddStaticChange(const MeshProxy& proxy)
{
    if (m_staticChanges.isEverything)
    {
        return;
    }
    if (m_staticChanges.spheres.size() == StaticCasterChanges::kMaxSpheres)
    {
        m_staticChanges.isEverything = true;
        return;
    }
    const core::WorldTransform& world = proxy.world;
    const glm::dvec3 center = world.m_scale * glm::dvec3(proxy.localBounds.GetCenter());
    m_staticChanges.spheres.push_back({world.m_position + world.m_rotation * center,
                                       glm::length(world.m_scale * glm::dvec3(proxy.localBounds.GetExtents()))});
}

void GpuScene::WritePreviousTransform(std::uint32_t slot, const glm::vec4 (&rows)[3], const glm::dvec3& offset)
{
    GpuPreviousTransform previous;
    for (int row = 0; row < 3; ++row)
    {
        previous.rows[static_cast<std::size_t>(row)] =
            glm::vec4(glm::vec3(rows[row]), static_cast<float>(offset[row]));
    }
    WriteElement(*m_previousTransforms, slot, previous);
}

void GpuScene::Update(const SceneProxy& scene, const RelativeScene& relative, const SceneResources& resources,
                      bool isUsingClusters)
{
    const bool isRefreshing = m_isInvalid || isUsingClusters != m_isUsingClusters;
    m_isInvalid = false;
    m_isUsingClusters = isUsingClusters;
    m_staticChanges.isEverything = isRefreshing;
    m_staticChanges.spheres.clear();
    ++m_frame;
    m_proxySlots.assign(scene.meshes.size(), kNoSlot);
    m_movedProxies.assign(scene.meshes.size(), 0);

    const auto collectBatches = [&](const Object& object) {
        m_unusedBatches.clear();
        for (const InstanceDrawData& draw : GetDraws().subspan(object.firstDraw, object.drawCount))
        {
            if (draw.batch != InstanceDrawData::kNotOpaque)
            {
                m_unusedBatches.push_back(draw.batch);
            }
        }
    };
    const auto removeBatches = [&] {
        for (const std::uint32_t batch : m_unusedBatches)
        {
            m_batches.Remove(batch);
        }
    };

    std::size_t objectCount = 0;
    for (const MeshInstance& instance : relative.GetMeshes())
    {
        const MeshProxy& proxy = scene.meshes[instance.proxyIndex];
        const GpuMesh* const mesh = resources.GetMeshes().Find(proxy.mesh);
        if (mesh == nullptr)
        {
            continue;
        }
        const auto [entry, isNew] = m_objects.try_emplace(proxy.objectId);
        Object& object = entry->second;
        const bool isRepeated = !isNew && object.lastFrame == m_frame;
        REALITY_ASSERT_MSG(!isRepeated, "Two meshes of the scene have the same MeshProxy::objectId");
        if (isRepeated)
        {
            continue;
        }
        object.lastFrame = m_frame;
        ++objectCount;
        if (isNew)
        {
            object.slot = Allocate(m_slots, 1);
        }
        m_proxySlots[instance.proxyIndex] = object.slot;

        WriteElement(*m_translations, object.slot, glm::vec4(glm::vec3(instance.localToRelative[3]), 0.0f));

        const MeshProxy& previous = object.proxy;
        const bool wasMirrored = !isNew && GetInstances()[object.slot].orientation < 0.0f;
        const bool hasNewDraws = isRefreshing || isNew || proxy.mesh.m_value != previous.mesh.m_value
            || instance.isMirrored != wasMirrored || !HasSameMaterials(scene, proxy, object.materials);
        const bool isReshaped = hasNewDraws || proxy.world.m_rotation != previous.world.m_rotation
            || proxy.world.m_scale != previous.world.m_scale
            || proxy.localBounds.GetMin() != previous.localBounds.GetMin()
            || proxy.localBounds.GetMax() != previous.localBounds.GetMax();
        const bool isChanged = isReshaped || proxy.isSelected != previous.isSelected
            || proxy.outlineColor != previous.outlineColor
            || proxy.isCastingShadows != previous.isCastingShadows || proxy.isMovable != previous.isMovable;
        const bool isMoved = isReshaped || proxy.world.m_position != previous.world.m_position;
        const MeshProxy before = previous;
        object.proxy = proxy;
        if (!isChanged && !isMoved)
        {
            if (object.isMoving) // It has stopped.
            {
                WritePreviousTransform(object.slot, GetInstances()[object.slot].localToWorld, glm::dvec3(0.0));
                object.isMoving = false;
            }
            continue;
        }

        if (hasNewDraws)
        {
            object.materials.resize(proxy.materialCount);
            for (std::uint32_t slot = 0; slot < proxy.materialCount; ++slot)
            {
                object.materials[slot] = ProxyMaterials::Get(scene, proxy, slot);
            }

            object.hasOpaque = false;
            collectBatches(object);
            const auto drawCount = static_cast<std::uint32_t>(mesh->submeshes.size());
            if (drawCount != object.drawCount)
            {
                if (object.drawCount != 0)
                {
                    m_drawRanges.Free(object.firstDraw, object.drawCount);
                }
                object.firstDraw = Allocate(m_drawRanges, drawCount);
                object.drawCount = drawCount;
            }
            for (const GpuMesh::Lod& lod : mesh->lods)
            {
                for (std::uint32_t i = 0; i < lod.submeshCount; ++i)
                {
                    const std::uint32_t submeshIndex = lod.firstSubmesh + i;
                    const core::MeshSubmesh& submesh = mesh->submeshes[submeshIndex];
                    const MaterialInstance material =
                        resources.GetMaterials().Find(ProxyMaterials::Get(scene, proxy, submesh.m_materialSlot));
                    InstanceDrawData draw;
                    draw.material = material.block;
                    draw.firstIndex = lod.firstIndex + submesh.m_firstIndex;
                    if (material.blendMode != core::MaterialBlendMode::Blend)
                    {
                        object.hasOpaque = true;
                        DrawBatchKey key;
                        key.firstIndex = draw.firstIndex;
                        key.indexCount = submesh.m_indexCount;
                        key.program = material.program;
                        key.variant.isMasked = material.blendMode == core::MaterialBlendMode::Masked;
                        key.variant.isTwoSided = material.isTwoSided;
                        key.variant.isMirrored = instance.isMirrored;
                        draw.batch = m_batches.Add(key);
                        draw.bucket = key.GetBucket();
                    }
                    WriteElement(*m_draws, object.firstDraw + submeshIndex, draw);
                }
            }
            removeBatches(); // After adding the new ones, so that those that are in both keep their id.
        }

        const std::uint32_t casterFlags = GetCasterFlags(proxy, object.hasOpaque);
        const bool isCasterChanged = isMoved || casterFlags != object.casterFlags;
        if (isCasterChanged && (object.casterFlags & GpuInstanceData::kFlagStaticCaster) != 0)
        {
            AddStaticChange(before);
        }
        if (isCasterChanged && (casterFlags & GpuInstanceData::kFlagStaticCaster) != 0)
        {
            AddStaticChange(proxy);
        }
        object.casterFlags = casterFlags;
        m_movedProxies[instance.proxyIndex] = isCasterChanged ? 1 : 0;

        GpuInstanceData data;
        SetTransform(instance, proxy.localBounds, data);
        // A new object, or one of another scene, was nowhere: it does not move.
        const bool isMoving = !isNew && m_hasHistory
            && (isMoved && (proxy.world.m_position != before.world.m_position
                            || proxy.world.m_rotation != before.world.m_rotation
                            || proxy.world.m_scale != before.world.m_scale));
        if (isMoving)
        {
            WritePreviousTransform(object.slot, GetInstances()[object.slot].localToWorld,
                                   before.world.m_position - proxy.world.m_position);
        }
        else if (isNew || isChanged || object.isMoving)
        {
            WritePreviousTransform(object.slot, data.localToWorld, glm::dvec3(0.0));
        }
        object.isMoving = isMoving;
        if (!isChanged)
        {
            continue;
        }

        data.mesh = mesh->index;
        data.outlineColor = proxy.outlineColor;
        data.firstDraw = object.firstDraw;
        data.flags = GpuInstanceData::kFlagActive | (proxy.isSelected ? GpuInstanceData::kFlagSelected : 0u)
            | (isUsingClusters && mesh->HasClusters() ? GpuInstanceData::kFlagClusters : 0u)
            | casterFlags;
        WriteElement(*m_instances, object.slot, data);
    }

    if (objectCount != m_objects.size())
    {
        for (auto entry = m_objects.begin(); entry != m_objects.end();)
        {
            const Object& object = entry->second;
            if (object.lastFrame == m_frame)
            {
                ++entry;
                continue;
            }
            if ((object.casterFlags & GpuInstanceData::kFlagStaticCaster) != 0)
            {
                AddStaticChange(object.proxy);
            }
            collectBatches(object);
            removeBatches();
            m_drawRanges.Free(object.firstDraw, object.drawCount);
            m_slots.Free(object.slot, 1);
            WriteElement(*m_instances, object.slot, GpuInstanceData{}); // Without kFlagActive.
            entry = m_objects.erase(entry);
        }
    }

    m_hasHistory = true;
    if (m_batches.Update())
    {
        m_commandIndices->Write(0, std::as_bytes(m_batches.GetCommandIndices()));
    }
}

SceneBufferIds GpuScene::AddUploadPass(rendercore::RenderGraph& graph)
{
    SceneBufferIds ids;
    ids.instances = m_instances->AddUploadPass(graph);
    ids.translations = m_translations->AddUploadPass(graph);
    ids.draws = m_draws->AddUploadPass(graph);
    ids.commandIndices = m_commandIndices->AddUploadPass(graph);
    ids.previousTransforms = m_previousTransforms->AddUploadPass(graph);
    return ids;
}

std::span<const GpuInstanceData> GpuScene::GetInstances() const noexcept
{
    return GetElements<GpuInstanceData>(*m_instances);
}

std::span<const glm::vec4> GpuScene::GetTranslations() const noexcept
{
    return GetElements<glm::vec4>(*m_translations);
}

std::span<const InstanceDrawData> GpuScene::GetDraws() const noexcept
{
    return GetElements<InstanceDrawData>(*m_draws);
}

} // namespace reality::renderer
