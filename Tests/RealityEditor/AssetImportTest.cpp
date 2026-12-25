#include "ScopedTempDirectory.h"

#include <RealityCore/Platform/FileSystem.h>
#include <RealityEditor/Import/CookQueue.h>
#include <RealityEditor/Import/CookWorkspace.h>
#include <RealityEditor/Import/ImportPlanner.h>

#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <thread>
#include <vector>

using namespace reality;

namespace
{

void Write(const std::filesystem::path& file, const char* text)
{
    std::filesystem::create_directories(file.parent_path());
    REQUIRE(core::FileSystem::WriteText(file, text));
}

} // namespace

TEST_CASE("An import brings what an OBJ names from its folder only and never replaces an asset")
{
    const ScopedTempDirectory temp;
    const std::filesystem::path in = temp.GetPath() / "in";
    const std::filesystem::path project = temp.GetPath() / "project";
    Write(in / "Box.obj", "mtllib Box.mtl\nmtllib ../secret.mtl\n");
    Write(in / "Box.mtl", "map_Kd -s 1 1 1 wood.png\n");
    Write(in / "wood.png", "pixels");
    Write(temp.GetPath() / "secret.mtl", "outside");
    Write(project / "Box.glb", "another model");

    const std::vector<std::filesystem::path> chosen{in / "Box.obj"};
    const editor::ImportPlan plan = editor::ImportPlanner::Plan(chosen, "", project, 1024);

    CHECK(plan.m_errors.empty());
    REQUIRE(plan.m_copies.size() == 3);
    CHECK(plan.m_copies[0].m_target == "Box_1.obj"); // Box.glb would be cooked as the same asset.
    CHECK(plan.m_copies[1].m_target == "Box.mtl");
    CHECK(plan.m_copies[2].m_target == "wood.png");
    CHECK_FALSE(editor::ImportPlanner::Plan(chosen, "", project, 4).m_errors.empty()); // Over the size limit.
}

TEST_CASE("An import whose cooker fails leaves the project as it was")
{
    const ScopedTempDirectory temp;
    const std::filesystem::path project = temp.GetPath() / "project";
    std::filesystem::create_directories(project);
    Write(temp.GetPath() / "New.png", "pixels");

    editor::CookQueue queue({.m_cooker = temp.GetPath() / "there-is-no-cooker",
                             .m_workDirectory = temp.GetPath() / "work",
                             .m_roots = {{project, {}}},
                             .m_platform = "windows"},
                            "");
    queue.Import({temp.GetPath() / "New.png"}, "");
    std::optional<editor::CookResult> result;
    for (int i = 0; i < 1000 && !result; ++i)
    {
        result = queue.Update();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    REQUIRE(result.has_value());
    CHECK_FALSE(result->m_errors.empty());
    CHECK(std::filesystem::is_empty(project));
    CHECK_FALSE(queue.IsBusy());
}

TEST_CASE("A source changed outside the editor is cooked again even if its size and time are the same")
{
    const ScopedTempDirectory temp;
    const std::filesystem::path source = temp.GetPath() / "project" / "Tiles.rmatgraph";
    const std::filesystem::path staging = temp.GetPath() / "staging";
    const std::vector<std::filesystem::path> roots{source.parent_path()};
    Write(source, "old");
    const auto time = std::filesystem::last_write_time(source);
    REQUIRE(editor::CookWorkspace::Sync(roots, staging).empty());

    Write(source, "new");
    std::filesystem::last_write_time(source, time);
    REQUIRE(editor::CookWorkspace::Sync(roots, staging).empty());

    CHECK(core::FileSystem::ReadText(staging / "Tiles.rmatgraph") == "new");
}
