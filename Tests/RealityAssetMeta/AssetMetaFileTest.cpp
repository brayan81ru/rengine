#include <RealityAssetMeta/CookProfile.h>
#include <RealityAssetMeta/AssetMetaFile.h>
#include <RealityAssetMeta/AssetMetaTypes.h>

#include <RealityCore/Reflection/MetadataValidator.h>
#include <RealityCore/Reflection/TypeRegistry.h>

#include <doctest/doctest.h>

#include <ostream> // doctest prints string_view.
#include <string>
#include <utility>
#include <vector>

using namespace reality::assetmeta;
using reality::core::TypeRegistry;

namespace
{

struct Types
{
    Types()
    {
        AssetMetaTypes::Register(registry);
        registry.Freeze();
    }

    TypeRegistry registry;
};

const char* const kModel = R"({
    "version": 1,
    "identity": "Props/Crate",
    "importer": "Model",
    "importerVersion": 1,
    "import": {
        "MaterialMode": "External",
        "Materials": [
            {
                "Name": "Planks",
                "Material": "Props/Crate/Planks.rmat"
            },
            {
                "IsUnnamed": true
            }
        ]
    },
    "cook": {
        "LodCount": 4,
        "LodTriangleRatio": 0.99,
        "Clusters": {
            "ConeWeight": 0.1
        }
    },
    "platforms": {
        "macos": {
            "Clusters": {
                "Enabled": false
            }
        }
    },
    "profiles": {
        "Demo": {
            "LodCount": 2
        }
    }
}
)";

} // namespace

TEST_CASE("A .rmeta reads back what it writes, with the same text")
{
    const Types types;
    std::vector<std::string> errors;
    const auto meta = AssetMetaFile::Read(types.registry, "Village/Crate.glb", kModel, errors);
    REQUIRE_MESSAGE(meta, (errors.empty() ? std::string() : errors.front()));
    CHECK(meta->m_identity == "Props/Crate");
    CHECK(meta->m_cook.m_base.Has("LodCount")); // Present with its default value: not the same as absent.
    CHECK(meta->m_cook.m_base.Has("Clusters.ConeWeight"));
    CHECK_FALSE(meta->m_cook.m_base.Has("Clusters.GroupSize"));
    CHECK(AssetMetaFile::Write(types.registry, *meta) == kModel);

    const auto texture = AssetMetaFile::MakeDefault("A/Wood.png");
    REQUIRE(texture);
    const std::string text = AssetMetaFile::Write(types.registry, *texture);
    CHECK(text == "{\n    \"version\": 1,\n    \"identity\": \"A/Wood\",\n    \"importer\": \"Texture\",\n"
                  "    \"importerVersion\": 1\n}\n");
    CHECK(AssetMetaFile::Read(types.registry, "A/Wood.png", "\xEF\xBB\xBF" + text, errors) == *texture);
}

TEST_CASE("A .rmeta that is not valid is refused with its reason")
{
    const Types types;
    const std::string head = R"({"version":1,"identity":"A","importer":"Texture","importerVersion":1)";
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"[]", "not a JSON object"},
        {head + R"(,"other":0})", "unknown key \"other\""},
        {head + R"(,"version":1})", "repeated key"},
        {head + R"(,"cook":{"Nope":1}})", "Nope: unknown setting"},
        {head + R"(,"cook":{"MaxDimension":"big"}})", "MaxDimension: expected a whole number"},
        {head + R"(,"cook":{"MaxDimension":0}})", "MaxDimension: out of range"},
        {head + R"(,"cook":{"ColorFormat":"Bc9"}})", "ColorFormat: expected the name"},
        {head + R"(,"platforms":{"amiga":{}}})", "amiga"},
        {head + R"(,"import":{"MaterialMode":"External"}})", "without import settings"},
        {R"({"version":2,"identity":"A","importer":"Texture","importerVersion":1})", "version"},
        {R"({"version":1,"identity":"A","importer":"Texture","importerVersion":2})", "newer version"},
        {R"({"version":1,"identity":"../A","importer":"Texture","importerVersion":1})", "identity"},
        {R"({"version":1,"identity":"A","importer":"Model","importerVersion":1})", "extension"},
        {std::string(100000, '['), "not valid JSON"},
    };
    for (const auto& [text, reason] : cases)
    {
        CAPTURE(reason);
        std::vector<std::string> errors;
        CHECK_FALSE(AssetMetaFile::Read(types.registry, "A.png", text, errors));
        std::string all;
        for (const std::string& error : errors)
        {
            all += error + "\n";
        }
        CHECK_MESSAGE(all.find(reason) != std::string::npos, all);
    }
}

TEST_CASE("Every setting has valid metadata for the editor")
{
    const Types types;
    const auto check = [&types](auto settings) {
        const auto* const type = AssetMetaTypes::GetType(types.registry, settings);
        REQUIRE(type != nullptr);
        for (const auto& issue :
             reality::core::MetadataValidator::Validate(*type, AssetMetaTypes::GetData(settings)))
        {
            FAIL_CHECK(issue.m_type << "." << issue.m_property << " " << issue.m_key << ": " << issue.m_message);
        }
    };
    check(AssetMetaTypes::MakeImportSettings(AssetImporterKind::Model));
    check(AssetMetaTypes::MakeCookSettings(AssetImporterKind::Model));
    check(AssetMetaTypes::MakeCookSettings(AssetImporterKind::Texture));
    check(AssetMetaTypes::MakeCookSettings(AssetImporterKind::Font));
    reality::assetmeta::CookProfile profile;
    CHECK(reality::core::MetadataValidator::Validate(*types.registry.Find<reality::assetmeta::CookProfile>(), &profile)
              .empty());
}
