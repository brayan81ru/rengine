#pragma once

#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Resources/BufferReadback.h>
#include <RealityRHI/Resources/ResourceUploader.h>

#include <doctest/doctest.h>
#include <nvrhi/nvrhi.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <vector>

// What the GPU tests of ray tracing share: square meshes and the rays of Shaders/Test/RayQueryTest.hlsl.

// A square of side 2 in the XY plane, centered at (centerX, 0, 0).
struct RayTracingTestMesh
{
    nvrhi::BufferHandle vertices;
    nvrhi::BufferHandle indices;
    nvrhi::rt::GeometryDesc geometry;
};

// cells: per side, so that there is something to compact.
inline RayTracingTestMesh CreateTestMesh(reality::rhi::Device& device, float centerX = 0.0f, std::uint32_t cells = 1)
{
    std::vector<float> positions;
    std::vector<std::uint32_t> indices;
    for (std::uint32_t y = 0; y <= cells; ++y)
    {
        for (std::uint32_t x = 0; x <= cells; ++x)
        {
            positions.push_back(centerX - 1.0f + 2.0f * static_cast<float>(x) / static_cast<float>(cells));
            positions.push_back(-1.0f + 2.0f * static_cast<float>(y) / static_cast<float>(cells));
            positions.push_back(0.0f);
        }
    }
    for (std::uint32_t y = 0; y < cells; ++y)
    {
        for (std::uint32_t x = 0; x < cells; ++x)
        {
            const std::uint32_t first = y * (cells + 1) + x;
            const std::uint32_t above = first + cells + 1;
            indices.insert(indices.end(), {first, first + 1, above + 1, first, above + 1, above});
        }
    }

    RayTracingTestMesh mesh;
    nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
    mesh.vertices = nvrhiDevice.createBuffer(nvrhi::BufferDesc()
                                                 .setByteSize(positions.size() * sizeof(float))
                                                 .setDebugName("Test vertices")
                                                 .setIsVertexBuffer(true)
                                                 .setIsAccelStructBuildInput(true)
                                                 .enableAutomaticStateTracking(nvrhi::ResourceStates::VertexBuffer));
    mesh.indices = nvrhiDevice.createBuffer(nvrhi::BufferDesc()
                                                .setByteSize(indices.size() * sizeof(std::uint32_t))
                                                .setDebugName("Test indices")
                                                .setIsIndexBuffer(true)
                                                .setIsAccelStructBuildInput(true)
                                                .enableAutomaticStateTracking(nvrhi::ResourceStates::IndexBuffer));
    REQUIRE(mesh.vertices);
    REQUIRE(mesh.indices);
    reality::rhi::ResourceUploader uploader(device);
    REQUIRE(uploader.UploadBuffer(*mesh.vertices, std::as_bytes(std::span(positions))));
    REQUIRE(uploader.UploadBuffer(*mesh.indices, std::as_bytes(std::span(indices))));
    REQUIRE(uploader.Submit());

    nvrhi::rt::GeometryTriangles triangles;
    triangles.vertexBuffer = mesh.vertices;
    triangles.vertexFormat = nvrhi::Format::RGB32_FLOAT;
    triangles.vertexStride = 3 * sizeof(float);
    triangles.vertexCount = static_cast<std::uint32_t>(positions.size() / 3);
    triangles.indexBuffer = mesh.indices;
    triangles.indexFormat = nvrhi::Format::R32_UINT;
    triangles.indexCount = static_cast<std::uint32_t>(indices.size());
    mesh.geometry.setTriangles(triangles);
    mesh.geometry.flags = nvrhi::rt::GeometryFlags::Opaque;
    return mesh;
}

inline nvrhi::rt::IndirectInstanceDesc TestInstance(std::uint64_t blasAddress, std::uint32_t id, float x = 0.0f)
{
    nvrhi::rt::IndirectInstanceDesc instance{};
    const float transform[12] = {1, 0, 0, x, 0, 1, 0, 0, 0, 0, 1, 0};
    std::memcpy(instance.transform, transform, sizeof(transform));
    instance.instanceID = id;
    instance.instanceMask = 0xFF;
    instance.blasDeviceAddress = blasAddress;
    return instance;
}

// InstanceID + 1 of what each of the rays hits, or 0.
using RayHits = std::array<std::uint32_t, 4>;

// Traces the four rays with a compute shader. Requires DeviceFeature::RayQuery.
class TestRayTracer
{
public:
    // shader: of Shaders/Test, with the bindings of RayQueryTest.
    explicit TestRayTracer(reality::rhi::Device& device, const std::string& shader = "RayQueryTest")
        : m_device(device)
    {
        nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
        std::ifstream file(REALITY_SHADER_OUTPUT_DIR "/Test/" + shader + ".mainCS.spv", std::ios::binary);
        const std::vector<char> code{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        REQUIRE_FALSE(code.empty());

        nvrhi::BindingLayoutDesc layout;
        layout.visibility = nvrhi::ShaderType::Compute;
        layout.bindingOffsets.shaderResource = 0;
        layout.bindingOffsets.unorderedAccess = 0;
        layout.addItem(nvrhi::BindingLayoutItem::RayTracingAccelStruct(0))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_UAV(1));
        m_layout = nvrhiDevice.createBindingLayout(layout);

        nvrhi::ComputePipelineDesc pipeline;
        pipeline.CS = nvrhiDevice.createShader(
            nvrhi::ShaderDesc().setShaderType(nvrhi::ShaderType::Compute).setEntryName("mainCS"), code.data(),
            code.size());
        pipeline.bindingLayouts.push_back(m_layout);
        m_pipeline = nvrhiDevice.createComputePipeline(pipeline);
        REQUIRE(m_pipeline);

        m_hits = nvrhiDevice.createBuffer(nvrhi::BufferDesc()
                                              .setByteSize(sizeof(RayHits))
                                              .setStructStride(sizeof(std::uint32_t))
                                              .setCanHaveUAVs(true)
                                              .setDebugName("Test hits")
                                              .enableAutomaticStateTracking(nvrhi::ResourceStates::UnorderedAccess));
        REQUIRE(m_hits);
    }

    nvrhi::IBuffer& GetHits() const { return *m_hits; }

    // Only the dispatch: the states are those of the list.
    void Dispatch(nvrhi::ICommandList& commandList, nvrhi::rt::IAccelStruct& scene)
    {
        nvrhi::BindingSetDesc bindings;
        bindings.addItem(nvrhi::BindingSetItem::RayTracingAccelStruct(0, &scene))
            .addItem(nvrhi::BindingSetItem::StructuredBuffer_UAV(1, m_hits));
        const nvrhi::BindingSetHandle set = m_device.GetNvrhi().createBindingSet(bindings, m_layout);
        nvrhi::ComputeState state;
        state.pipeline = m_pipeline;
        state.bindings = {set};
        commandList.setComputeState(state);
        commandList.dispatch(1);
    }

private:
    reality::rhi::Device& m_device;
    nvrhi::BindingLayoutHandle m_layout;
    nvrhi::ComputePipelineHandle m_pipeline;
    nvrhi::BufferHandle m_hits;
};

// Waits for the GPU and returns what the last copy of the hits has.
inline RayHits ReadHits(reality::rhi::Device& device, reality::rhi::BufferReadback& readback)
{
    readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
    REQUIRE(device.WaitIdle());
    RayHits hits{};
    REQUIRE(readback.Read(std::as_writable_bytes(std::span(hits))));
    return hits;
}
