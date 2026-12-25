#include "MaterialProject.h"

#include <RealityAssetMeta/Material/MaterialSourceFile.h>
#include <RealityAssetMeta/Material/MaterialWriter.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Reflection/PropertyMetadata.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Commands/PropertyOverrideCommand.h>
#include <RealityEditor/Material/MaterialDocument.h>
#include <RealityEditor/Material/MaterialLivePreview.h>
#include <RealityEditor/Preview/PreviewStage.h>
#include <RealityEditor/Properties/PropertyHandle.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditor/Viewport/EditorCamera.h>
#include <RealityRenderer/Scene/SceneProxy.h>

#include <doctest/doctest.h>

#include <chrono>
#include <thread>

using namespace reality;
using namespace reality::editor;

namespace
{

struct Fixture
{
    Fixture()
    {
        core::CoreMaterialShaders::Register(shaders);
        shaders.Freeze();
        catalog.Wait();
    }

    std::unique_ptr<MaterialDocument> Open(const char* path)
    {
        std::vector<std::string> errors;
        auto document = MaterialDocument::Open(FindAsset(catalog, path), catalog, shaders, errors);
        INFO((errors.empty() ? std::string() : errors.front()));
        REQUIRE(document);
        return document;
    }

    // The bytes of the cooked file are those of the description.
    void CheckCooked(MaterialDocument& document, const char* path) const
    {
        REQUIRE(document.GetDescription());
        const auto bytes = core::FileSystem::ReadBinary(project.cooked / path);
        REQUIRE(bytes);
        CHECK(*bytes == assetmeta::MaterialWriter::Write(*document.GetDescription()));
    }

    MaterialProject project;
    core::ThreadPool workers{2};
    core::MaterialShaderRegistry shaders;
    AssetCatalog catalog{project.CatalogDesc(), workers};
};

PropertyHandle Handle(MaterialDocument& document, const char* component, const std::string& path)
{
    return {document.GetProperties(), {PropertyObject{}}, {component, path}};
}

template <class T>
void Set(MaterialDocument& document, const char* component, const std::string& path, const T& value)
{
    const PropertyHandle property = Handle(document, component, path);
    PropertyValue next = document.GetProperties().Read({}, property.GetAddress());
    REQUIRE(next.template Get<T>() != nullptr);
    *next.template Get<T>() = value;
    CHECK(document.GetSession().SetOnce(property, next) == PropertyWriteResult::Success);
}

template <class T>
T Get(MaterialDocument& document, const char* component, const std::string& path)
{
    const PropertyValue value = document.GetProperties().Read({}, {component, path});
    REQUIRE(value.template Get<T>() != nullptr);
    return *value.template Get<T>();
}

void Override(MaterialDocument& document, const char* component, const std::string& path, bool isOverridden)
{
    MaterialPropertySource& properties = document.GetProperties();
    document.GetHistory().Push("Override", std::make_unique<PropertyOverrideCommand>(
                                               properties, properties, PropertyAddress{component, path},
                                               std::vector<PropertyObject>{PropertyObject{}}, isOverridden));
}

} // namespace

TEST_CASE("MaterialEditor: the parameters of the shader have their metadata")
{
    Fixture fixture;
    const auto document = fixture.Open("Materials/Paint.rmat");
    MaterialPropertySource& properties = document->GetProperties();
    std::vector<PropertyAddress> rows = properties.GetParameters();
    const std::vector<PropertyAddress> textures = properties.GetTextures();
    rows.insert(rows.end(), textures.begin(), textures.end());
    CHECK(rows.size() == 12);
    for (const PropertyAddress& row : rows)
    {
        const PropertyDescription description = properties.Describe(row);
        REQUIRE(description);
        CHECK(description.m_metadata->contains(core::PropertyMetadata::kDisplayName));
        CHECK(description.m_metadata->contains(core::PropertyMetadata::kTooltip));
        CHECK(description.m_metadata->contains(core::PropertyMetadata::kCategory));
    }
    for (const char* const name : {"MetallicFactor", "RoughnessFactor"})
    {
        const core::Metadata& metadata = *properties.Describe({"Parameters", name}).m_metadata;
        CHECK(std::get<double>(metadata.find(core::PropertyMetadata::kMin)->second) == 0.0);
        CHECK(std::get<double>(metadata.find(core::PropertyMetadata::kMax)->second) == 1.0);
    }
}

TEST_CASE("MaterialEditor: every edit of a master has undo, and saving cooks what was shown")
{
    Fixture fixture;
    const auto document = fixture.Open("Materials/Paint.rmat");
    const assetmeta::MaterialSource original = document->GetSource();
    fixture.CheckCooked(*document, "Materials/Paint.rmat");
    CHECK_FALSE(document->IsModified());

    const core::AssetId checker = core::AssetId::FromPath("Textures/Checker.dds");
    Set(*document, "Parameters", "MetallicFactor", 0.5f);
    Set(*document, "Parameters", "NormalScale", 2.0f);
    Set(*document, "Textures", "MetallicRoughnessTexture", checker);
    Set(*document, "Textures", "BaseColorTexture.Filter", core::MaterialFilter::Nearest);
    Set(*document, "Material", "BlendMode", core::MaterialBlendMode::Masked);
    Set(*document, "Material", "AlphaCutoff", 0.25f);
    Set(*document, "Material", "TwoSided", true);
    CHECK(document->IsModified());
    REQUIRE(document->GetDescription());
    // A data texture of an image that is used as color is another file.
    bool hasVariant = false;
    for (const auto& texture : document->GetDescription()->m_textures)
    {
        hasVariant = hasVariant || texture.m_texture == core::AssetId::FromPath("Textures/Checker_linear.dds");
    }
    CHECK(hasVariant);
    const assetmeta::MaterialSource edited = document->GetSource();
    while (document->GetHistory().Undo()) {}
    CHECK(document->GetSource() == original);
    CHECK_FALSE(document->IsModified());
    while (document->GetHistory().Redo()) {}
    CHECK(document->GetSource() == edited);

    std::string error;
    REQUIRE_MESSAGE(document->Save(error), error);
    CHECK_FALSE(document->IsModified());
    fixture.project.Cook();
    document->RefreshInheritance();
    fixture.CheckCooked(*document, "Materials/Paint.rmat");

    // Without a masked blend mode the cutoff is not written.
    Set(*document, "Material", "BlendMode", core::MaterialBlendMode::Opaque);
    REQUIRE_MESSAGE(document->Save(error), error);
    const auto text = core::FileSystem::ReadText(fixture.project.sources / "Materials" / "Paint.rmaterial");
    CHECK(text->find("alphaCutoff") == std::string::npos);
}

TEST_CASE("MaterialEditor: an instance overrides, inherits and changes its parent with undo")
{
    Fixture fixture;
    const auto document = fixture.Open("Materials/Blue.rmat");
    MaterialPropertySource& properties = document->GetProperties();
    fixture.CheckCooked(*document, "Materials/Blue.rmat");
    CHECK(Get<float>(*document, "Parameters", "RoughnessFactor") == 0.2f);
    CHECK(properties.IsReadOnly({}, {"Parameters", "RoughnessFactor"}));
    CHECK(properties.IsReadOnly({}, {"Material", "BlendMode"}));
    CHECK(properties.GetOrigin({}, {"Parameters", "RoughnessFactor"}) == "From Paint");

    const assetmeta::MaterialSource original = document->GetSource();
    Override(*document, "Parameters", "RoughnessFactor", true);
    Set(*document, "Parameters", "RoughnessFactor", 0.8f);
    Override(*document, "Textures", "BaseColorTexture", true);
    Set(*document, "Textures", "BaseColorTexture.AddressU", core::MaterialAddressMode::ClampToEdge);
    const assetmeta::MaterialSource sampled = document->GetSource();
    Override(*document, "Textures", "BaseColorTexture", false);
    CHECK(document->GetHistory().Undo());
    CHECK(document->GetSource() == sampled); // The sampling comes back with the texture.
    while (document->GetHistory().Undo()) {}
    CHECK(document->GetSource() == original);
    while (document->GetHistory().Redo()) {}
    std::string error;
    REQUIRE_MESSAGE(document->Save(error), error);
    fixture.project.Cook();
    document->RefreshInheritance();
    fixture.CheckCooked(*document, "Materials/Blue.rmat");

    // Neither itself nor one of its instances.
    CHECK_FALSE(document->SetParent(core::AssetId::FromPath("Materials/Blue.rmat")));
    const auto master = fixture.Open("Materials/Paint.rmat");
    CHECK_FALSE(master->SetParent(core::AssetId::FromPath("Materials/Blue.rmat")));
    CHECK_FALSE(master->SetShader("Missing"));
}

TEST_CASE("MaterialEditor: a material that is not valid is not saved and says why")
{
    Fixture fixture;
    fixture.project.Write("Materials/Paint.rmaterial",
                          R"({ "shader": "Core_PBR", "parameters": { "Nothing": 1.0 } })");
    const auto document = fixture.Open("Materials/Paint.rmat");
    CHECK_FALSE(document->GetDescription());
    REQUIRE_FALSE(document->GetErrors().empty());
    CHECK(document->GetErrors().front().find("Nothing") != std::string::npos);
    std::string error;
    CHECK_FALSE(document->Save(error));
    CHECK(error.find("Nothing") != std::string::npos);
}

TEST_CASE("MaterialEditor: the preview gives values as parameters and the rest as a draft")
{
    Fixture fixture;
    const auto session = SceneSession::Create(fixture.project.cooked, fixture.workers);
    REQUIRE(session);
    const core::AssetId paint = core::AssetId::FromPath("Materials/Paint.rmat");
    PreviewStage stage;
    stage.ShowMaterial(paint);
    stage.Update();
    const EditorCamera camera;
    renderer::SceneProxy proxy;
    const auto extract = [&] { session->ExtractPreview(stage.GetWorld(), camera, {64, 64}, proxy); };
    // Until what is new has been announced.
    const auto wait = [&] {
        for (int i = 0; i < 5000; ++i)
        {
            extract();
            if (!proxy.assets.loadedMaterials.empty())
            {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return false;
    };
    REQUIRE(wait());

    const auto document = fixture.Open("Materials/Paint.rmat");
    MaterialLivePreview live(session->GetExtractor(), paint);
    Set(*document, "Parameters", "MetallicFactor", 0.5f);
    live.Show(*document->GetDescription());
    REQUIRE(wait()); // The first one is a draft.
    Set(*document, "Parameters", "MetallicFactor", 0.75f);
    live.Show(*document->GetDescription());
    extract();
    CHECK(proxy.assets.loadedMaterials.empty());
    CHECK(proxy.assets.materialParameters.size() == 1);
    Set(*document, "Material", "TwoSided", true);
    live.Show(*document->GetDescription());
    REQUIRE(wait());
    live.Stop();
    REQUIRE(wait()); // Back to the cooked file.
}
