#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Project/GameContentCommandLine.h>
#include <RealityCore/Project/GameContentLocator.h>
#include <RealityCore/Project/ProjectFile.h>
#include <RealityCore/Project/ProjectLayout.h>

#include "ScopedTempDirectory.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace reality::core;

TEST_CASE("Project.rproject round trips and keeps what it does not know")
{
    const std::string previous = "; mine\n[Project]\nFormatVersion = 1\nName = Old\nColor = red\n";
    const ProjectDescriptor descriptor{"My Game", "0.1.0"};
    const std::string text = ProjectFile::Write(descriptor, previous);
    CHECK(text.find("; mine") != std::string::npos);
    CHECK(text.find("Color = red") != std::string::npos);
    std::string error;
    CHECK(ProjectFile::Read(text, error) == descriptor);
    CHECK(ProjectFile::Read(ProjectFile::Write(descriptor), error) == descriptor);

    CHECK_FALSE(ProjectFile::Read("[Project]\nFormatVersion = 2\nName = A\n", error));
    CHECK(error.find("newer") != std::string::npos);
    CHECK_FALSE(ProjectFile::Read("[Project]\nName = A\n", error));
    CHECK(error.find("FormatVersion") != std::string::npos);
    CHECK_FALSE(ProjectFile::Read("[Project]\nFormatVersion = 1\nName = a/b\n", error));
    CHECK(error.find("Name") != std::string::npos);
    for (const char* name : {"", ".", "a.", " a", "con", "Lpt1.txt", "a:b", "a\tb"})
    {
        CAPTURE(name);
        CHECK_FALSE(ProjectFile::IsValidName(name));
    }
    CHECK(ProjectFile::IsValidName("Console 2"));
}

TEST_CASE("GameContentLocator finds a project and a deployed game")
{
    const ScopedTempDirectory directory;
    const std::string text = ProjectFile::Write({"Game", {}});
    const std::filesystem::path project = directory.GetPath() / "Project";
    const std::filesystem::path deployed = directory.GetPath() / "Deployed";
    for (const auto& root : {project, deployed})
    {
        REQUIRE(FileSystem::CreateDirectories(root));
        REQUIRE(FileSystem::WriteText(root / "Project.rproject", text));
    }
    GameContentRequest request;
    request.m_platform = "linux";
    request.m_deployedDirectory = deployed;
    std::string error;
    auto content = GameContentLocator::Find(request, error);
    REQUIRE(content.has_value());
    CHECK(content->m_cookedDirectory == deployed / "Cooked");
    CHECK(content->m_configFile == deployed / "ProjectSettings" / "Engine.ini");
    CHECK(content->m_scalabilityFile.empty());

    std::vector<std::string> arguments = {"--cvar", "a=1", "--project", *Paths::ToUtf8(project), "--profile", "A B"};
    REQUIRE(GameContentCommandLine::Take(arguments, request).empty());
    CHECK(arguments == std::vector<std::string>{"--cvar", "a=1"});
    content = GameContentLocator::Find(request, error);
    REQUIRE(content.has_value());
    CHECK(content->m_descriptor.m_name == "Game");
    CHECK(content->m_cookedDirectory == project / "Library" / "Cooked" / "Profile-A+B");

    request.m_profile = "../x";
    CHECK_FALSE(GameContentLocator::Find(request, error));
    request.m_profile.clear();
    request.m_project = directory.GetPath();
    CHECK_FALSE(GameContentLocator::Find(request, error));

    arguments = {"--profile", "Demo"};
    GameContentRequest empty;
    CHECK_FALSE(GameContentCommandLine::Take(arguments, empty).empty());
}
