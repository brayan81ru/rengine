#include "ScopedTempDirectory.h"
#include "TestAssets.h"

#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Formats/ManifestFormat.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Threading/ThreadPool.h>
#include <RealityEditor/Commands/SceneEditState.h>
#include <RealityEditor/Documents/SceneDocument.h>
#include <RealityEditor/Documents/SceneRecovery.h>
#include <RealityEditor/Scene/SceneOperations.h>
#include <RealityEditor/Scene/SceneSession.h>

#include <doctest/doctest.h>

using namespace reality;
using namespace reality::editor;

TEST_CASE("SceneDocument: save and reopen, a failed write, the undo mark and the recovery copy")
{
    const ScopedTempDirectory directory;
    const std::filesystem::path assets = directory.GetPath() / "Assets";
    REQUIRE(core::FileSystem::CreateDirectories(assets));
    REQUIRE(core::FileSystem::WriteBinary(assets / core::ManifestFormat::kFileName, TestManifest(TestManifest::SampleAssets()).Build()));
    core::ThreadPool workers(2);
    const std::unique_ptr<SceneSession> session = SceneSession::Create(assets, workers);
    REQUIRE(session != nullptr);
    SceneEditState state(*session);
    SceneDocument document(*session, state);
    CHECK_FALSE(document.IsModified());

    SceneOperations(state).Create(EntityTemplate::Cube);
    CHECK(document.IsModified());
    const std::size_t count = session->GetEntityCount();
    const std::filesystem::path file = directory.GetPath() / "Level.rscene";
    REQUIRE(document.Save(file).empty());
    CHECK_FALSE(document.IsModified());
    CHECK(session->GetName() == "Level");
    const auto saved = core::FileSystem::ReadBinary(file);
    REQUIRE(saved);

    SceneOperations(state).Create(EntityTemplate::Sphere);
    CHECK(state.Undo());
    CHECK_FALSE(document.IsModified());

    // A directory cannot be replaced: nothing changes.
    CHECK_FALSE(document.Save(assets).empty());
    CHECK(session->GetName() == "Level");
    CHECK(core::FileSystem::ReadBinary(file) == saved);

    session->New();
    state.BeginFrame();
    session->Open(file);
    session->Update();
    state.BeginFrame();
    CHECK(session->GetEntityCount() == count);
    CHECK_FALSE(document.IsModified());
    std::string error;
    CHECK(document.Serialize(error) == saved);

    SceneOperations(state).Create(EntityTemplate::Sphere);
    {
        SceneRecovery recovery(document, workers, directory.GetPath());
        CHECK_FALSE(recovery.Find());
        recovery.Update(1000.0);
    } // The destructor waits for the writing, and keeps the copy: as after a crash.

    session->New();
    state.BeginFrame();
    SceneRecovery next(document, workers, directory.GetPath());
    const auto copy = next.Find();
    REQUIRE(copy);
    CHECK(copy->original == file);
    session->OpenRecovery(copy->file, copy->original);
    session->Update();
    state.BeginFrame();
    CHECK(session->GetEntityCount() == count + 1);
    CHECK(session->GetFile() == file);
    CHECK(document.IsModified());
    next.Discard();
    CHECK_FALSE(next.Find());
}
