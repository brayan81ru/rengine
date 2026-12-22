// Entry point of the tests that need a GPU. Without a usable one it returns the code that CTest
// reports as skipped.
#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include <RealityRHI/Device/Device.h>
#include <RealityRHI/Device/DeviceDesc.h>

#include <cstdio>

namespace
{

constexpr int kSkipCode = 77;

const char* ToText(reality::rhi::DeviceCreateStatus status)
{
    using reality::rhi::DeviceCreateStatus;
    switch (status)
    {
    case DeviceCreateStatus::Success:
        return "success";
    case DeviceCreateStatus::VulkanUnavailable:
        return "Vulkan is not available";
    case DeviceCreateStatus::NoCompatibleGpu:
        return "no compatible GPU";
    case DeviceCreateStatus::Failed:
        break;
    }
    return "failed";
}

} // namespace

int main(int argc, char** argv)
{
    using namespace reality::rhi;

    DeviceCreateStatus status = DeviceCreateStatus::Failed;
    if (!Device::Create({}, &status) && (status == DeviceCreateStatus::VulkanUnavailable ||
                                         status == DeviceCreateStatus::NoCompatibleGpu))
    {
        std::printf("SKIPPED: %s. The log above says why.\n", ToText(status));
        return kSkipCode;
    }
    // The log of the device above has its capabilities.
    std::printf("Device probe: %s\n", ToText(status));
    std::fflush(stdout);

    doctest::Context context(argc, argv);
    return context.run();
}
