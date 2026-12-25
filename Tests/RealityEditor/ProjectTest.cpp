#include "ScopedTempDirectory.h"

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Project/ProjectFile.h>
#include <RealityEditor/Project/EditorProject.h>
#include <RealityEditor/Project/ProjectCreator.h>
#include <RealityEditor/Project/RecentProjects.h>

#include <doctest/doctest.h>

#include <filesystem>
#include <string>

using namespace reality;
namespace fs = std::filesystem;

TEST_CASE("Project: creating from a template, and one editor at a time")
{
    const ScopedTempDirectory temp;
    const fs::path source = temp.GetPath() / "Template";
    REQUIRE(core::FileSystem::CreateDirectories(source / "Assets"));
    REQUIRE(core::FileSystem::WriteText(source / "Project.rproject", "[Project]\nFormatVersion = 1\nName = T\n"));
    REQUIRE(core::FileSystem::WriteText(source / "Assets" / "a.txt", "a"));

    editor::ProjectCreateDesc desc;
    desc.m_name = "bad/name";
    desc.m_parent = temp.GetPath();
    desc.m_template = source;
    desc.m_engineVersion = "0.1.0";
    CHECK_FALSE(editor::ProjectCreator::Validate(desc).empty());
    desc.m_name = "Game";
    std::string error;
    const auto layout = editor::ProjectCreator::Create(desc, error);
    REQUIRE(layout);
    CHECK(fs::exists(layout->GetAssetDirectory() / "a.txt"));
    CHECK(fs::exists(layout->GetRoot() / ".gitignore"));
    CHECK_FALSE(fs::exists(temp.GetPath() / "Game.creating"));
    CHECK_FALSE(editor::ProjectCreator::Validate(desc).empty()); // Not empty any more.

    auto first = editor::EditorProject::Open(*layout, editor::ProjectAccess::Edit, error);
    REQUIRE(first);
    CHECK(first->GetDescriptor().m_name == "Game");
    CHECK_FALSE(editor::EditorProject::Open(*layout, editor::ProjectAccess::Edit, error));
    CHECK(error.find("already open") != std::string::npos);
    CHECK(editor::EditorProject::Open(*layout, editor::ProjectAccess::ReadOnly, error));

    first->GetUserState().m_lastScene = "Scenes/A.rscene";
    CHECK(first->SaveUserState());
    first.reset();
    const auto second = editor::EditorProject::Open(*layout, editor::ProjectAccess::Edit, error);
    REQUIRE(second);
    CHECK(second->GetUserState().m_lastScene == "Scenes/A.rscene");
}

TEST_CASE("Project: the recent list keeps the last one first, without repeats")
{
    editor::RecentProjects recent;
    recent.Add({.m_root = "/a", .m_library = {}, .m_name = "A", .m_openedAt = 1});
    recent.Add({.m_root = "/b", .m_library = {}, .m_name = "B", .m_openedAt = 2});
    recent.Add({.m_root = "/a", .m_library = {}, .m_name = "A2", .m_openedAt = 3});
    const editor::RecentProjects read = editor::RecentProjects::Read(recent.Write());
    REQUIRE(read.GetProjects().size() == 2);
    CHECK(read.GetProjects()[0].m_name == "A2");
    CHECK(read.GetProjects()[0].m_openedAt == 3);
    CHECK(read.GetProjects()[1].m_name == "B");
}
