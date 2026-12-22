// Shaders/Core_PBR and Lighting.hlsli, evaluated in the GPU, against the formulas of Filament in double.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "FilamentReference.h"
#include "SceneFixture.h"

#include "Resources/GpuFactory.h"

#include <RealityRHI/Resources/BufferReadback.h>
#include <RealityRenderCore/Shaders/ComputePipelineRequest.h>
#include <ShaderLayouts/Test/CorePbrTest.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

using namespace reality;

namespace
{

struct CorePbrCase
{
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    float perceptualRoughness = 1.0f;
    glm::vec3 view{0.0f, 0.0f, 1.0f};
    float metallic = 0.0f;
    glm::vec3 toLight{0.0f, 0.0f, 1.0f};
    float reflectance = 0.5f;
    glm::vec3 baseColor{1.0f};
    float cosAngularRadius = 1.0f;
    glm::vec3 illuminance{1.0f};
    float sinAngularRadius = 0.0f;
    glm::vec2 dfg{0.0f, 1.0f};
    glm::vec2 reserved{0.0f};
};

struct CorePbrResult
{
    glm::vec3 luminance;
    float distribution;
    glm::vec3 dielectricFresnel;
    float visibility;
    glm::vec3 metalFresnel;
    float roughness;
    glm::vec3 dielectricCompensation;
    float reserved0;
    glm::vec3 metalCompensation;
    float reserved1;
    glm::vec3 lightDirection;
    float reserved2;
};

static_assert(shaderlayout::Test::CorePbrTest::CorePbrCase::Matches<CorePbrCase>());
static_assert(shaderlayout::Test::CorePbrTest::CorePbrResult::Matches<CorePbrResult>());

std::vector<CorePbrResult> Evaluate(rhi::Device& device, const std::vector<CorePbrCase>& cases)
{
    const rendercore::ShaderDirectory directory(REALITY_SHADER_OUTPUT_DIR);
    rendercore::ShaderLibrary shaders(device, directory);
    rendercore::PipelineLibrary pipelines(device, shaders);

    const auto createBuffer = [&](const char* name, std::size_t size, std::size_t stride, bool isWritten) {
        nvrhi::BufferDesc desc;
        desc.byteSize = size;
        desc.structStride = static_cast<std::uint32_t>(stride);
        desc.canHaveUAVs = isWritten;
        desc.debugName = name;
        desc.enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
        return renderer::GpuFactory::CreateBuffer(device, desc);
    };
    const nvrhi::BufferHandle input =
        createBuffer("Cases", cases.size() * sizeof(CorePbrCase), sizeof(CorePbrCase), false);
    const nvrhi::BufferHandle output =
        createBuffer("Results", cases.size() * sizeof(CorePbrResult), sizeof(CorePbrResult), true);
    REQUIRE(input);
    REQUIRE(output);

    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.visibility = nvrhi::ShaderType::Compute;
    layoutDesc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(0))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_UAV(1));
    const nvrhi::BindingLayoutHandle layout = renderer::GpuFactory::CreateLayout(device, layoutDesc);
    REQUIRE(layout);
    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(0, input))
        .addItem(nvrhi::BindingSetItem::StructuredBuffer_UAV(1, output));
    const nvrhi::BindingSetHandle set = renderer::GpuFactory::CreateSet(device, setDesc, *layout);
    REQUIRE(set);

    rendercore::ComputePipelineRequest request;
    request.shader = {"Test/CorePbrTest", "mainCS", nvrhi::ShaderType::Compute, {}};
    request.bindingLayouts.push_back(layout);
    nvrhi::ComputeState state;
    state.pipeline = pipelines.Get(pipelines.RequestNow(request));
    REQUIRE(state.pipeline != nullptr);
    state.bindings.push_back(set);

    const nvrhi::CommandListHandle commands = device.GetNvrhi().createCommandList();
    rhi::BufferReadback readback(device);
    commands->open();
    commands->writeBuffer(input, cases.data(), cases.size() * sizeof(CorePbrCase));
    commands->setComputeState(state);
    commands->dispatch(static_cast<std::uint32_t>((cases.size() + 63) / 64));
    REQUIRE(readback.Record(*commands, *output));
    commands->close();
    device.GetNvrhi().executeCommandList(commands);
    readback.MarkSubmitted(nvrhi::CommandQueue::Graphics);
    REQUIRE(device.WaitIdle());
    std::vector<CorePbrResult> results(cases.size());
    REQUIRE(readback.Read(std::as_writable_bytes(std::span(results))));
    return results;
}

// The same values with every library, unlike std::uniform_real_distribution.
class Random
{
public:
    double Next() { return m_engine() / 4294967296.0; }

    // Uniform over the sphere.
    glm::dvec3 NextDirection()
    {
        const double z = Next() * 2.0 - 1.0;
        const double phi = Next() * 2.0 * std::numbers::pi;
        const double r = std::sqrt(1.0 - z * z);
        return {r * std::cos(phi), r * std::sin(phi), z};
    }

private:
    std::mt19937 m_engine{20150825};
};

CorePbrCase MakeCase(Random& random, bool isNearHighlight)
{
    CorePbrCase test;
    const glm::dvec3 n = random.NextDirection();
    glm::dvec3 v = random.NextDirection();
    v = glm::dot(n, v) < 0.0 ? -v : v;
    glm::dvec3 l = random.NextDirection();
    l = glm::dot(n, l) < 0.0 ? -l : l;
    test.perceptualRoughness = static_cast<float>(random.Next());
    if (isNearHighlight)
    {
        // Within some widths of the lobe.
        const double roughness = std::pow(FilamentReference::GetRoughness(test.perceptualRoughness), 2.0);
        const glm::dvec3 h = glm::normalize(n + random.NextDirection() * (roughness * 2.0 * random.Next()));
        l = 2.0 * glm::dot(v, h) * h - v;
    }
    test.normal = glm::vec3(n);
    test.view = glm::vec3(v);
    test.toLight = glm::vec3(l);
    // Between a dielectric and a metal, and also exactly them, where the engine gives what Filament does.
    test.metallic = static_cast<float>(std::clamp(random.Next() * 2.0 - 0.5, 0.0, 1.0));
    test.reflectance = static_cast<float>(random.Next());
    test.baseColor = glm::vec3(glm::dvec3(random.Next(), random.Next(), random.Next()));
    test.illuminance = glm::vec3(glm::dvec3(random.Next(), random.Next(), random.Next()) * 1000.0);
    test.dfg = glm::vec2(glm::dvec2(random.Next() * 0.1, 0.4 + 0.6 * random.Next()));
    return test;
}

FilamentReference::Material GetMaterial(const CorePbrCase& test)
{
    return {glm::dvec3(test.baseColor), test.metallic, test.perceptualRoughness, test.reflectance};
}

double RelativeError(double value, double expected)
{
    return expected == 0.0 ? std::abs(value) : std::abs(value - expected) / std::abs(expected);
}

double RelativeError(const glm::vec3& value, const glm::dvec3& expected)
{
    return std::max({RelativeError(value.x, expected.x), RelativeError(value.y, expected.y),
                     RelativeError(value.z, expected.z)});
}

constexpr double kTolerance = 0.01;

} // namespace

TEST_CASE("Core_PBR: every term is the one of Filament, and metallic interpolates the light")
{
    RunValidated([](rhi::Device& device) {
        Random random;
        std::vector<CorePbrCase> cases;
        for (int i = 0; i < 20000; ++i)
        {
            cases.push_back(MakeCase(random, i % 2 == 0));
        }
        const std::vector<CorePbrResult> results = Evaluate(device, cases);

        double distribution = 0.0;
        double visibility = 0.0;
        double fresnel = 0.0;
        double compensation = 0.0;
        double luminance = 0.0;
        double pureLuminance = 0.0;
        double roughness = 0.0;
        std::uint32_t used = 0;
        std::uint32_t pure = 0;
        for (std::size_t i = 0; i < cases.size(); ++i)
        {
            const CorePbrCase& test = cases[i];
            const CorePbrResult& result = results[i];
            FilamentReference::Material material = GetMaterial(test);
            material.metallic = 0.0;
            const FilamentReference::Pixel dielectric = FilamentReference::GetPixel(material, test.dfg.y);
            material.metallic = 1.0;
            const FilamentReference::Pixel metal = FilamentReference::GetPixel(material, test.dfg.y);
            // Without the error of the length of 32 bits, to which 1 - NoH^2 is very sensitive.
            const glm::dvec3 n = glm::normalize(glm::dvec3(test.normal));
            const glm::dvec3 v = glm::normalize(glm::dvec3(test.view));
            const glm::dvec3 l = glm::normalize(glm::dvec3(test.toLight));
            // Nearly parallel to the surface, 32 bits do not give the cosine: it is almost black.
            if (glm::dot(n, l) < 1e-4)
            {
                continue;
            }
            ++used;
            const FilamentReference::Shading expected = FilamentReference::Shade(dielectric, n, v, l);
            const FilamentReference::Shading expectedMetal = FilamentReference::Shade(metal, n, v, l);
            distribution = std::max(distribution, RelativeError(result.distribution, expected.distribution));
            visibility = std::max(visibility, RelativeError(result.visibility, expected.visibility));
            fresnel = std::max({fresnel, RelativeError(result.dielectricFresnel, expected.fresnel),
                                RelativeError(result.metalFresnel, expectedMetal.fresnel)});
            compensation =
                std::max({compensation, RelativeError(result.dielectricCompensation, dielectric.energyCompensation),
                          RelativeError(result.metalCompensation, metal.energyCompensation)});
            roughness = std::max(roughness, RelativeError(result.roughness, dielectric.roughness));

            const glm::dvec3 illuminance(test.illuminance);
            const glm::dvec3 mixture = FilamentReference::ShadeMixture(GetMaterial(test), test.dfg.y, n, v, l);
            luminance = std::max(luminance, RelativeError(result.luminance, mixture * illuminance));
            if (test.metallic == 0.0f || test.metallic == 1.0f)
            {
                // Without the mixture of the reference: directly what Filament gives.
                ++pure;
                const FilamentReference::Shading& shading = test.metallic == 0.0f ? expected : expectedMetal;
                const glm::dvec3 filament = (shading.diffuse + shading.specular) * illuminance;
                pureLuminance = std::max(pureLuminance, RelativeError(result.luminance, filament));
            }
        }
        MESSAGE("Maximum relative errors of ", used, " cases: D ", distribution, ", V ", visibility, ", F ", fresnel,
                ", compensation ", compensation, ", luminance ", luminance, "; of the ", pure,
                " that are only dielectric or metal: luminance ", pureLuminance);
        CHECK(used > 18000);
        CHECK(pure > 8000);
        CHECK(distribution < kTolerance);
        CHECK(visibility < kTolerance);
        CHECK(fresnel < kTolerance);
        CHECK(compensation < kTolerance);
        CHECK(roughness < kTolerance);
        CHECK(luminance < kTolerance);
        CHECK(pureLuminance < kTolerance);
    });
}

TEST_CASE("Core_PBR: the light of the Sun comes from the nearest point of its disc, as in Filament")
{
    RunValidated([](rhi::Device& device) {
        Random random;
        std::vector<CorePbrCase> cases;
        std::vector<double> radii;
        for (int i = 0; i < 20000; ++i)
        {
            CorePbrCase& test = cases.emplace_back(MakeCase(random, i % 2 == 0));
            // From the lowest radius of Filament to its highest one: 0.25 and 20 degrees.
            const double radius = glm::radians(0.25 * std::pow(80.0, random.Next()));
            test.cosAngularRadius = static_cast<float>(std::cos(radius));
            test.sinAngularRadius = static_cast<float>(std::sin(radius));
            radii.push_back(radius);
        }
        const std::vector<CorePbrResult> results = Evaluate(device, cases);

        double direction = 0.0;
        double luminance = 0.0;
        std::uint32_t used = 0;
        std::uint32_t inside = 0;
        for (std::size_t i = 0; i < cases.size(); ++i)
        {
            const CorePbrCase& test = cases[i];
            const glm::dvec3 n = glm::normalize(glm::dvec3(test.normal));
            const glm::dvec3 v = glm::normalize(glm::dvec3(test.view));
            const glm::dvec3 center = glm::normalize(glm::dvec3(test.toLight));
            const glm::dvec3 nearest = FilamentReference::SampleSunAreaLight(center, radii[i], n, v);
            direction = std::max(direction, glm::length(glm::dvec3(results[i].lightDirection) - nearest));
            if (glm::dot(n, nearest) < 1e-4)
            {
                continue;
            }
            ++used;
            inside += glm::dot(glm::reflect(-v, n), center) >= std::cos(radii[i]) ? 1u : 0u;
            const glm::dvec3 illuminance(test.illuminance);
            const glm::dvec3 expected = FilamentReference::ShadeMixture(GetMaterial(test), test.dfg.y, n, v, nearest);
            luminance = std::max(luminance, RelativeError(results[i].luminance, expected * illuminance));
        }
        MESSAGE("Maximum errors of ", used, " cases, ", inside, " with the reflection in the disc: direction ",
                direction, ", luminance ", luminance);
        CHECK(used > 18000);
        CHECK(inside > 1000);
        CHECK(direction < 0.0001);
        CHECK(luminance < kTolerance);
    });
}

TEST_CASE("Core_PBR: extreme values give finite results")
{
    RunValidated([](rhi::Device& device) {
        std::vector<CorePbrCase> cases;
        for (const float roughness : {0.0f, 1.0f})
        {
            for (const glm::vec3& view : {glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(1.0f, 0.0f, 0.0f),
                                          glm::vec3(0.0f, 0.0f, -1.0f)})
            {
                for (const glm::vec3& light : {glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(1.0f, 0.0f, 0.0f),
                                               glm::vec3(-1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, -1.0f)})
                {
                    for (const float radius : {0.0f, 0.0047f})
                    {
                        CorePbrCase& test = cases.emplace_back();
                        test.perceptualRoughness = roughness;
                        test.view = view;
                        test.toLight = light;
                        test.cosAngularRadius = std::cos(radius);
                        test.sinAngularRadius = std::sin(radius);
                    }
                }
            }
        }
        for (const CorePbrResult& result : Evaluate(device, cases))
        {
            for (int channel = 0; channel < 3; ++channel)
            {
                CHECK(std::isfinite(result.luminance[channel]));
                CHECK(result.luminance[channel] >= 0.0f);
            }
        }
    });
}
