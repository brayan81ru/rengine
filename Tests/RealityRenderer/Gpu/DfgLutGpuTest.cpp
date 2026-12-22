// The table of the BRDF against its integral in the CPU.
#include "../../RealityRHI/Gpu/ValidatedDevice.h"
#include "FilamentReference.h"
#include "SceneFixture.h"

#include "Environment/DfgLut.h"
#include "RendererContext.h"

#include <RealityRenderCore/Bindings/BindingSetCache.h>
#include <RealityRenderCore/RDG/RdgPassContext.h>

#include <doctest/doctest.h>

#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

using namespace reality;

TEST_CASE("DfgLut: it is the integral of the BRDF, and it is computed once")
{
    RunValidated([](rhi::Device& device) {
        SceneFixture f(device);
        rendercore::BindingSetCache bindingSets(device);
        const renderer::RendererContext context{device, f.pipelines, *f.tables, f.samplers, bindingSets};
        const auto lut = renderer::DfgLut::Create(context);
        REQUIRE(lut);
        constexpr std::uint32_t kSize = renderer::DfgLut::kSize;

        // A graph that is not executed does not count.
        CHECK(lut->AddToGraph(f.graph) != rendercore::RdgTextureId::Invalid);
        CHECK(f.graph.GetPasses().size() == 1);

        const nvrhi::TextureHandle target = f.CreateTarget({kSize, kSize}, renderer::DfgLut::kFormat);
        std::vector<std::vector<std::byte>> readbacks;
        for (std::size_t frame = 0; frame < 2; ++frame)
        {
            f.RunFrame({},
                       [&](rendercore::RenderGraph& graph) {
                           const rendercore::RdgTextureId source = lut->AddToGraph(graph);
                           CHECK(graph.GetPasses().size() == 1 - frame);
                           const rendercore::RdgTextureId copy = graph.ImportTexture("Target", *target);
                           graph.AddPass("CopyOut", rendercore::RdgPassKind::Copy)
                               .Read(source, rendercore::RdgAccess::CopyRead)
                               .Write(copy, rendercore::RdgAccess::CopyWrite, rendercore::RdgLoad::Discard)
                               .Execute([source, copy](const rendercore::RdgPassContext& pass) {
                                   pass.GetCommandList().copyTexture(&pass.GetTexture(copy), {},
                                                                     &pass.GetTexture(source), {});
                               });
                       },
                       std::span(&target, 1), readbacks);
        }

        double fromSamples = 0.0;
        double fromIntegral = 0.0;
        double inFirstColumn = 0.0;
        double compensation = 0.0; // Relative, of a white metal: 1 / dfg.g.
        const auto read = [&](std::uint32_t x, std::uint32_t y) {
            std::array<std::uint16_t, 4> halves{};
            std::memcpy(halves.data(), readbacks[0].data() + (std::size_t{y} * kSize + x) * sizeof(halves),
                        sizeof(halves));
            CHECK(halves[2] == 0);
            CHECK(halves[3] == 0);
            return glm::dvec2(glm::unpackHalf1x16(halves[0]), glm::unpackHalf1x16(halves[1]));
        };
        const auto distance = [](const glm::dvec2& a, const glm::dvec2& b) {
            return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
        };
        // With steps that visit the borders.
        for (std::uint32_t y = 0; y < kSize; y = y + 9 < kSize || y == kSize - 1 ? y + 9 : kSize - 1)
        {
            for (std::uint32_t x = 0; x < kSize; x = x + 9 < kSize || x == kSize - 1 ? x + 9 : kSize - 1)
            {
                const double NoV = (x + 0.5) / kSize;
                const double roughness = std::pow((y + 0.5) / kSize, 2.0);
                const glm::dvec2 value = read(x, y);
                fromSamples = std::max(fromSamples, distance(value, FilamentReference::ComputeDfg(NoV, roughness)));
                // The table starts below the lowest roughness that is used, 0.045.
                if (y < 5)
                {
                    continue;
                }
                const glm::dvec2 integral = FilamentReference::IntegrateDfg(NoV, roughness);
                const double error = distance(value, integral);
                const double relative = std::abs(integral.y / value.y - 1.0);
                INFO("NoV ", NoV, " roughness ", roughness, ": ", value.x, " ", value.y, " instead of ", integral.x,
                     " ", integral.y);
                // In the first column, 0.2 degrees from the plane of the surface, 1024 samples are not enough for more.
                CHECK(error < (x == 0 ? 0.02 : 0.01));
                CHECK(relative < 0.02);
                (x == 0 ? inFirstColumn : fromIntegral) = std::max(x == 0 ? inFirstColumn : fromIntegral, error);
                compensation = std::max(compensation, relative);
                if (x % 36 == 0 && y % 36 == 0)
                {
                    // The reference itself, against another way to sample it.
                    CHECK(distance(FilamentReference::ComputeDfg(NoV, roughness, 65536), integral) < 0.002);
                }
            }
        }
        MESSAGE("Maximum differences: ", fromSamples, " from the 1024 samples of Filament and ", fromIntegral,
                " from the integral, or ", inFirstColumn,
                " in the first column; relative, in the energy compensation, ", compensation);
        CHECK(fromSamples < 0.001);
    });
}
