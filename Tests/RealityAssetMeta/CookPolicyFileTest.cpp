#include <RealityAssetMeta/AssetIndexFile.h>
#include <RealityAssetMeta/AssetMetaTypes.h>
#include <RealityAssetMeta/CookPolicyFile.h>

#include <RealityCore/Reflection/TypeRegistry.h>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace reality::assetmeta;

TEST_CASE("Assets.rcook and the index read back what they write")
{
    reality::core::TypeRegistry types;
    AssetMetaTypes::Register(types);
    types.Freeze();
    const std::string text = R"({
    "version": 1,
    "profiles": [
        {
            "name": "Demo",
            "platform": "linux"
        }
    ],
    "importers": {
        "Texture": {
            "importerVersion": 1,
            "cook": {
                "RefinePasses": 4
            },
            "profiles": {
                "Demo": {
                    "MaxDimension": 2048
                }
            }
        }
    }
}
)";
    std::vector<std::string> errors;
    const auto policy = CookPolicyFile::Read(types, text, errors);
    REQUIRE_MESSAGE(policy, (errors.empty() ? std::string() : errors.front()));
    CHECK(CookPolicyFile::Write(types, *policy) == text);
    CHECK(policy->MakeTarget("Demo") == CookTarget{CookPlatform::Linux, "Demo"});
    CHECK_FALSE(policy->MakeTarget("demo"));

    for (const char* wrong : {R"({"version":1,"profiles":[{"name":"A","platform":"windows"},)"
                              R"({"name":"a","platform":"linux"}]})",
                              R"({"version":1,"profiles":[{"name":"A/B","platform":"windows"}]})",
                              R"({"version":1,"importers":{"Scene":{"importerVersion":1}}})",
                              R"({"version":1,"importers":{"Texture":{}}})", R"({"version":2})"})
    {
        CAPTURE(wrong);
        CHECK_FALSE(CookPolicyFile::Read(types, wrong, errors));
    }

    const std::vector<AssetIndexEntry> entries = {{"B.glb", AssetImporterKind::Model, {"B.rmesh", "B/M.rmat"}},
                                                  {"A.png", AssetImporterKind::Texture, {"A.dds"}}};
    const std::string index = AssetIndexFile::Write(entries);
    const auto read = AssetIndexFile::Read(index, errors);
    REQUIRE(read);
    CHECK(*read == std::vector<AssetIndexEntry>{entries[1], entries[0]});
    CHECK(AssetIndexFile::Write(*read) == index);
}
