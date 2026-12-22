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

} // namespace

int main(int argc, char** argv)
{
    using namespace reality::rhi;

    DeviceCreateStatus status = DeviceCreateStatus::Failed;
    if (!Device::Create({}, &status) && (status == DeviceCreateStatus::VulkanUnavailable ||
                                         status == DeviceCreateStatus::NoCompatibleGpu))
    {
        std::puts("SKIPPED: this machine has no usable GPU");
        return kSkipCode;
    }

    doctest::Context context(argc, argv);
    return context.run();
}
