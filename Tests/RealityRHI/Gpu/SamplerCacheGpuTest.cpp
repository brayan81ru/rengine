#include "ValidatedDevice.h"

#include <RealityRHI/Device/DeviceCaps.h>
#include <RealityRHI/Resources/SamplerCache.h>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <thread>

using namespace reality::rhi;
using nvrhi::SamplerDesc;

TEST_CASE("Sampler cache: one sampler per adapted description, from any thread")
{
    RunValidated([](Device& device) {
        SamplerCache cache(device);
        const SamplerDesc desc = SamplerDesc().setMaxAnisotropy(16.0f);

        std::array<nvrhi::SamplerHandle, 8> samplers;
        {
            std::array<std::thread, 8> threads;
            for (std::size_t i = 0; i < threads.size(); ++i)
            {
                threads[i] = std::thread([&cache, &desc, &samplers, i] { samplers[i] = cache.Get(desc); });
            }
            for (std::thread& thread : threads)
            {
                thread.join();
            }
        }
        REQUIRE(samplers[0]);
        for (const nvrhi::SamplerHandle& sampler : samplers)
        {
            CHECK(sampler == samplers[0]);
        }

        {
            const ScopedCVar anisotropy("r.Textures.MaxAnisotropy", std::int32_t{1});
            const nvrhi::SamplerHandle limited = cache.Get(desc);
            REQUIRE(limited);
            CHECK(limited != samplers[0]);
            CHECK(limited->getDesc().maxAnisotropy == 1.0f);
        }
        CHECK(cache.Get(desc) == samplers[0]);

        // Every kind of sampler the engine may create, for the validation layers.
        using nvrhi::SamplerReductionType;
        for (const SamplerReductionType type : {SamplerReductionType::Comparison,
                                                SamplerReductionType::Minimum, SamplerReductionType::Maximum})
        {
            const SamplerDesc special = SamplerDesc().setReductionType(type);
            const bool isSupported = SamplerCache::Adapt(special, device.GetCaps(), 16.0f).has_value();
            CHECK(static_cast<bool>(cache.Get(special)) == isSupported);
        }
        CHECK(cache.Get(SamplerDesc()
                            .setAllAddressModes(nvrhi::SamplerAddressMode::Border)
                            .setBorderColor(nvrhi::Color(0.f, 0.f, 0.f, 1.f))
                            .setMipBias(-0.5f)));
        CHECK_FALSE(cache.Get(SamplerDesc().setAllAddressModes(nvrhi::SamplerAddressMode::MirrorOnce)));
    });
}
