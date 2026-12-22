// Which binding sets the cache shares, and for how long, with synchronization validation.
#include "../../RealityRHI/Gpu/ScopedCVar.h"
#include "../../RealityRHI/Gpu/ValidatedDevice.h"

#include <RealityRenderCore/Bindings/BindingSetCache.h>

#include <doctest/doctest.h>

#include <cstdint>

using namespace reality;

TEST_CASE("BindingSetCache: one set for each description, until it is no longer used")
{
    RunValidated([](rhi::Device& device) {
        nvrhi::IDevice& nvrhiDevice = device.GetNvrhi();
        nvrhi::BindingLayoutDesc layoutDesc;
        layoutDesc.visibility = nvrhi::ShaderType::Pixel;
        layoutDesc.addItem(nvrhi::BindingLayoutItem::Sampler(0).setSize(2));
        const nvrhi::BindingLayoutHandle layout = nvrhiDevice.createBindingLayout(layoutDesc);
        const nvrhi::BindingLayoutHandle otherLayout = nvrhiDevice.createBindingLayout(layoutDesc);
        const nvrhi::SamplerHandle linear = nvrhiDevice.createSampler(nvrhi::SamplerDesc().setAllFilters(true));
        const nvrhi::SamplerHandle nearest = nvrhiDevice.createSampler(nvrhi::SamplerDesc().setAllFilters(false));
        const nvrhi::SamplerHandle rare = nvrhiDevice.createSampler(nvrhi::SamplerDesc().setMaxAnisotropy(4.0f));
        const auto isRareKept = [&rare] {
            rare->AddRef();
            return rare->Release() > 1;
        };
        REQUIRE(layout);
        REQUIRE(otherLayout);
        const auto describe = [](nvrhi::ISampler* first, nvrhi::ISampler* second) {
            return nvrhi::BindingSetDesc()
                .addItem(nvrhi::BindingSetItem::Sampler(0, first).setArrayElement(0))
                .addItem(nvrhi::BindingSetItem::Sampler(0, second).setArrayElement(1));
        };

        rendercore::BindingSetCache cache(device);
        cache.BeginFrame();
        nvrhi::IBindingSet* const set = cache.Get(describe(linear, nearest), *layout);
        REQUIRE(set != nullptr);
        CHECK(cache.Get(describe(linear, nearest), *layout) == set);
        CHECK(cache.Get(describe(nearest, linear), *layout) != set);
        CHECK(cache.Get(describe(linear, nearest), *otherLayout) != set);
        REQUIRE(cache.Get(describe(rare, rare), *layout) != nullptr);
        CHECK(isRareKept());

        // Only the one that is used stays.
        const ScopedCVar retained("r.BindingSets.RetainedFrames", std::int32_t{4});
        for (int frame = 0; frame < 3; ++frame)
        {
            cache.BeginFrame();
            CHECK(cache.Get(describe(linear, nearest), *layout) == set);
        }
        CHECK(isRareKept());
        for (int frame = 0; frame < 3; ++frame)
        {
            cache.BeginFrame();
            CHECK(cache.Get(describe(linear, nearest), *layout) == set);
        }
        CHECK_FALSE(isRareKept());

        REQUIRE(cache.Get(describe(rare, rare), *layout) != nullptr);
        cache.Clear();
        CHECK_FALSE(isRareKept());
    });
}
