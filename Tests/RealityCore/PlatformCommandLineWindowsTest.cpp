// Only Windows can hand a process an argument that is not valid Unicode from a portable test, so
// this one starts itself again with such an argument.
#include "ScopedTempDirectory.h"

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformCommandLine.h>
#include <RealityCore/Platform/PlatformPaths.h>

#include <doctest/doctest.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <string>

using namespace reality::core;

TEST_CASE("PlatformCommandLine child: an argument with an unpaired surrogate" * doctest::skip())
{
    const auto arguments = PlatformCommandLine::GetArguments();
    REQUIRE(arguments);
    REQUIRE(arguments->size() >= 4u);
    CHECK((*arguments)[arguments->size() - 3] == "before");
    CHECK((*arguments)[arguments->size() - 2].empty());
    CHECK(arguments->back() == "after");
    // Tells the parent that this test ran: an exit code of zero also means that nothing matched.
    const auto marker = Paths::FromUtf8((*arguments)[arguments->size() - 4]);
    REQUIRE(marker);
    CHECK(FileSystem::WriteText(*marker, "ran"));
}

TEST_CASE("PlatformCommandLine: an argument that is not Unicode becomes empty and keeps its position")
{
    const auto program = PlatformPaths::ExecutablePath();
    REQUIRE(program);
    const ScopedTempDirectory directory;
    const auto marker = directory.GetPath() / "marker";
    std::wstring commandLine = L"\"" + program->wstring() +
                               L"\" \"--test-case=PlatformCommandLine child*\" --no-skip \"" + marker.wstring() +
                               L"\" before bad";
    commandLine += static_cast<wchar_t>(0xD800);
    commandLine += L" after";

    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    REQUIRE(CreateProcessW(program->c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                           &startup, &process));
    const DWORD wait = WaitForSingleObject(process.hProcess, 60000);
    DWORD exitCode = 1;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    CHECK(wait == WAIT_OBJECT_0);
    CHECK(exitCode == 0u);
    CHECK(FileSystem::ReadText(marker) == "ran");
}
