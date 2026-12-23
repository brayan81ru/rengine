#pragma once

#include "../CoreMaterials.h"
#include "SceneFixture.h"

#include "RendererContext.h"
#include "Shadows/CascadedShadows.h"

#include <RealityCore/Math/Glm.h>
#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderer/Scene/RelativeScene.h>

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace reality::renderer
{
class ClusterCulling;
class FrameBuffers;
class GpuScene;
class InstanceCulling;
class SceneBindings;
class SceneResources;
class ShadowDepthPass;
}

// The shadow of the Sun at points of the world, without an image: only the maps are drawn, by the classes of the engine,
// and Shaders/Test/ShadowTest.hlsl reads them. The first directional light of the scene is the Sun, and nothing is seen
// from the camera: it only says where the cascades are.
struct ShadowFixture : SceneFixture
{
    // Of a pixel at 1080p with a lens of 28 mm.
    static constexpr float kReceiverError = 7.94e-4f;

    struct Point
    {
        glm::dvec3 position{0.0};
        glm::vec3 normal{0.0f, 1.0f, 0.0f};
    };

    // ShadowTestResult of the shader.
    struct Result
    {
        float visibility = 0.0f;
        float casterDistance = 0.0f;
        std::uint32_t cascade = 0;
        float blend = 0.0f;
    };

    explicit ShadowFixture(reality::rhi::Device& usedDevice);
    ~ShadowFixture();

    // Of the mesh of a box or a sphere, that does not move. rotation: around the center.
    reality::renderer::MeshProxy& AddStatic(reality::core::AssetId mesh, reality::core::AssetId material,
                                            const glm::dvec3& position, const glm::dvec3& scale = glm::dvec3(1.0),
                                            const glm::dquat& rotation = glm::dquat(1.0, 0.0, 0.0, 0.0));
    // A quad that faces +Y. halfSize: meters.
    reality::renderer::MeshProxy& AddGround(reality::core::AssetId quad, reality::core::AssetId material,
                                            double halfSize, const glm::dvec3& position = glm::dvec3(0.0));

    reality::renderer::DirectionalLightProxy& SetSun(const glm::dvec3& toLight);

    // Runs a frame, with the maps that it needs, and evaluates the points.
    std::vector<Result> Evaluate(std::span<const Point> points);

protected:
    // What a frame with shadows starts with. It has to outlive the execution of its graph, so there is only one.
    struct Frame;

    // To give to RunFrame: the assets that have arrived, and then the scene in the GPU, with the depth pass ready.
    void ApplyAssets();
    const Frame& AddScene(reality::rendercore::RenderGraph& graph);

    // Waits for the GPU.
    void ReadBuffer(nvrhi::IBuffer& buffer, std::span<std::byte> data);

    std::unique_ptr<Frame> frame;

public:
    const reality::renderer::CascadedShadows::Stats& GetStats() const { return shadows->GetStats(); }

    reality::rendercore::BindingSetCache bindingSets;
    reality::renderer::RendererContext context;
    std::unique_ptr<reality::renderer::FrameBuffers> buffers;
    std::unique_ptr<reality::renderer::GpuScene> gpuScene;
    std::unique_ptr<reality::renderer::SceneBindings> bindings;
    std::unique_ptr<reality::renderer::InstanceCulling> instanceCulling;
    std::unique_ptr<reality::renderer::ClusterCulling> clusterCulling;
    std::unique_ptr<reality::renderer::ShadowDepthPass> depthPass;
    std::unique_ptr<CoreMaterials> materials;
    std::unique_ptr<reality::renderer::SceneResources> resources;
    std::unique_ptr<reality::renderer::CascadedShadows> shadows;
    reality::renderer::RelativeScene relative;
    nvrhi::SamplerHandle pointClamp;
    nvrhi::BindingLayoutHandle layout;
    nvrhi::ComputePipelineHandle pipeline;
};
