#include <RealityRHI/Device/DeviceFeatureSet.h>

#include <doctest/doctest.h>

#include <ostream>

using namespace reality::rhi;

TEST_CASE("Every feature has a name that parses back")
{
    for (std::size_t index = 0; index < kDeviceFeatureCount; ++index)
    {
        const auto feature = static_cast<DeviceFeature>(index);
        CHECK_FALSE(ToString(feature).empty());
        CHECK(ParseDeviceFeature(ToString(feature)) == feature);
    }
    CHECK(ToString(DeviceFeature::Count).empty());
    CHECK(ToString(DeviceFeature::MeshShader) == "MeshShader");
    CHECK_FALSE(ParseDeviceFeature("Mesh"));
}

TEST_CASE("Parsing a list ignores spaces, case, empty and unknown names")
{
    DeviceFeatureSet expected;
    expected.Add(DeviceFeature::RayQuery);
    expected.Add(DeviceFeature::MeshShader);

    CHECK(DeviceFeatureSet::Parse(" rayquery ,, MeshShader,Nope , ") == expected);
    CHECK(DeviceFeatureSet::Parse("") == DeviceFeatureSet{});
    CHECK(DeviceFeatureSet::Parse(" , ,") == DeviceFeatureSet{});
}
