#include "AssetImage.h"
#include "ScopedTempDirectory.h"
#include "TestAssets.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Input/InputSystem.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Assets/AssetCatalog.h>
#include <RealityEditor/Assets/AssetPicker.h>
#include <RealityEditor/Documents/AssetDocumentContext.h>
#include <RealityEditor/Documents/AssetDocumentHost.h>
#include <RealityEditor/Documents/IAssetDocument.h>
#include <RealityEditor/Inspector/InspectorRegistry.h>
#include <RealityEditor/Preview/PreviewStage.h>
#include <RealityEditor/Project/ProjectUserStateFile.h>
#include <RealityEditor/Scene/SceneSession.h>
#include <RealityEditorUI/Dialogs/DialogManager.h>
#include <RealityEditorUI/Toasts/ToastManager.h>
#include <RealityEngine/ImGui/ImGuiImages.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/World.h>

#include "FakeInputSource.h"

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

using namespace reality;
using namespace reality::editor;

namespace
{

struct FakeDocument final : IAssetDocument
{
    explicit FakeDocument(core::AssetId id)
        : asset(id)
    {
    }

    core::AssetId GetAsset() const noexcept override { return asset; }
    void Draw(const AssetDocumentArea&) override {}
    void DrawDetails() override {}
    PreviewFrame GetPreviewFrame() const override { return {}; }
    void OnAssetsChanged() override {}
    std::string_view GetSettingsName() const noexcept override { return "fake"; }
    bool HasUnappliedChanges() const override { return isModified; }
    bool ApplyChanges() override { return true; }
    void DiscardChanges() override { isModified = false; }
    void Undo() override {}
    void Redo() override {}
    void EndFrame() override {}

    core::AssetId asset{};
    bool isModified = false;
};

AssetCatalogEntry Entry(const char* path, core::AssetType type)
{
    AssetCatalogEntry entry;
    entry.m_id = core::AssetId::FromPath(path);
    entry.m_type = type;
    entry.m_name = path;
    entry.m_path = path;
    return entry;
}

} // namespace

TEST_CASE("AssetDocumentHost: one tab per asset, and closing with changes asks first")
{
    const ScopedTempDirectory directory;
    const std::filesystem::path assets = directory.GetPath() / "Assets";
    REQUIRE(core::FileSystem::CreateDirectories(assets));
    REQUIRE(core::FileSystem::WriteBinary(assets / core::ManifestFormat::kFileName,
                                          TestManifest(TestManifest::SampleAssets()).Build()));
    core::ThreadPool workers(2);
    const std::unique_ptr<SceneSession> session = SceneSession::Create(assets, workers);
    REQUIRE(session != nullptr);
    AssetCatalogDesc desc;
    desc.m_cookedDirectory = assets;
    AssetCatalog catalog(std::move(desc), workers);
    AssetPicker picker(catalog);
    InspectorRegistry inspectors;
    core::MaterialShaderRegistry shaders;
    engine::ImGuiImages images;
    FakeInputSource source;
    core::InputSystem input(source);
    editorui::DialogManager dialogs;
    editorui::ToastManager toasts;
    AssetDocumentContext context{.m_catalog = catalog,
                                 .m_picker = picker,
                                 .m_inspectors = inspectors,
                                 .m_shaders = shaders,
                                 .m_session = *session,
                                 .m_images = images,
                                 .m_input = input,
                                 .m_cvars = core::CVarRegistry::Get(),
                                 .m_dialogs = dialogs,
                                 .m_toasts = toasts};
    AssetDocumentHost host(context);
    FakeDocument* last = nullptr;
    host.Register(core::AssetType::Mesh, [&last](const AssetCatalogEntry& entry, std::vector<std::string>&) {
        auto document = std::make_unique<FakeDocument>(entry.m_id);
        last = document.get();
        return document;
    });
    const AssetCatalogEntry first = Entry("A.rmesh", core::AssetType::Mesh);
    const AssetCatalogEntry second = Entry("B.rmesh", core::AssetType::Mesh);

    CHECK_FALSE(host.Open(Entry("C.rmat", core::AssetType::Material)));
    REQUIRE(host.Open(first));
    REQUIRE(host.Open(second));
    REQUIRE(host.Open(first));
    CHECK(host.GetDocuments().size() == 2);
    CHECK(host.GetActive()->GetAsset() == first.m_id);
    host.ShowScene();
    CHECK(host.GetActive() == nullptr);

    last->isModified = true; // The one of second.
    host.Close(second.m_id);
    CHECK(dialogs.GetPendingCount() == 1);
    CHECK(host.GetDocuments().size() == 2);
    host.Close(first.m_id); // Without changes, at once.
    CHECK(dialogs.GetPendingCount() == 1);
    CHECK(host.GetDocuments().size() == 1);
    host.CloseWithoutAsking(second.m_id);
    CHECK(host.GetDocuments().empty());
    host.EndFrame();
}

TEST_CASE("PreviewStage: the asset stands on the ground, and the shape of a material changes")
{
    PreviewStage stage;
    stage.ShowMaterial(core::AssetId::FromPath("M.rmat"));
    CHECK(stage.IsMaterial());
    CHECK(stage.GetBounds().GetMin().y == doctest::Approx(0.0f).epsilon(0.01));
    CHECK(stage.GetBounds().GetMax().y == doctest::Approx(1.0f).epsilon(0.01));
    PreviewSettings settings = stage.GetSettings();
    settings.m_shape = PreviewShape::Capsule;
    settings.m_exposureStops = 1.0f;
    const engine::CameraComponent before = stage.GetOptics();
    stage.SetSettings(settings);
    stage.Update();
    CHECK(stage.GetBounds().GetMax().y == doctest::Approx(2.0f).epsilon(0.01));
    CHECK(stage.GetOptics().m_shutterSpeed == doctest::Approx(before.m_shutterSpeed * 2.0f));
    stage.ShowMesh(core::AssetId::FromPath("M.rmesh"), core::Aabb({1.0f, -3.0f, 1.0f}, {3.0f, -1.0f, 3.0f}));
    CHECK_FALSE(stage.IsMaterial());
    CHECK(stage.GetBounds().GetCenter().x == doctest::Approx(0.0f));
    CHECK(stage.GetBounds().GetMin().y == doctest::Approx(0.0f).epsilon(0.01));
    CHECK(stage.GetWorld().GetRegistry().view<engine::Entity>().size() == 4);

    // A larger asset has a larger ground, which is never scaled: its grid is of 1 m.
    const auto findGround = [&stage](const char* path) {
        const engine::Registry& registry = stage.GetWorld().GetRegistry();
        for (const auto [entity, mesh] : registry.view<const engine::MeshComponent>().each())
        {
            if (mesh.m_mesh == core::AssetId::FromPath(path))
            {
                CHECK(mesh.m_materials.empty());
                return stage.GetWorld().GetTransforms().GetWorld(entity).m_scale == glm::dvec3(1.0);
            }
        }
        return false;
    };
    CHECK(findGround("Engine/Preview/Ground12.rmesh"));
    stage.ShowMesh(core::AssetId::FromPath("M.rmesh"), core::Aabb(glm::vec3(-10.0f), glm::vec3(10.0f)));
    CHECK(findGround("Engine/Preview/Ground192.rmesh"));
    stage.ShowMesh(core::AssetId::FromPath("M.rmesh"), core::Aabb(glm::vec3(-1000.0f), glm::vec3(1000.0f)));
    CHECK(findGround("Engine/Preview/Ground768.rmesh"));
}

TEST_CASE("The width of the details of the asset editors is kept with the state of the user")
{
    ProjectUserState state;
    CHECK(ProjectUserStateFile::Read(ProjectUserStateFile::Write(state)) == state);
    state.m_documentDetailsWidth = 420;
    CHECK(ProjectUserStateFile::Read(ProjectUserStateFile::Write(state)) == state);
}
