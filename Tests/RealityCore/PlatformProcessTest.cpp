#include "ScopedTempDirectory.h"

#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformProcess.h>

#include <doctest/doctest.h>

#include <atomic>

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

using namespace reality::core;
using namespace std::chrono_literals;

namespace
{

const std::filesystem::path& Probe()
{
    static const std::filesystem::path path = Paths::FromUtf8(REALITY_PROCESS_PROBE).value();
    return path;
}

ProcessResult RunProbe(const std::vector<std::string>& arguments, std::chrono::milliseconds timeout = 30s)
{
    return PlatformProcess::Run(Probe(), arguments, timeout);
}

std::string Echoed(const std::vector<std::string>& arguments)
{
    std::string text;
    for (const std::string& argument : arguments)
    {
        text += std::to_string(argument.size()) + ':' + argument;
    }
    return text;
}

} // namespace

TEST_CASE("PlatformProcess: arguments arrive as they are")
{
    const std::vector<std::string> values = {"plain",
                                             "with spaces",
                                             "",
                                             "\"quoted\"",
                                             "a \" b",
                                             "trailing\\",
                                             "trailing space\\",
                                             "\\\\server\\share\\",
                                             "back\\\"slash quote",
                                             "tab\there",
                                             "new\nline",
                                             "ñandú 日本 🎮",
                                             "%PATH% $HOME ^ & | > < ;"};
    std::vector<std::string> arguments = {"echo"};
    arguments.insert(arguments.end(), values.begin(), values.end());

    const ProcessResult result = RunProbe(arguments);
    CHECK(result.status == ProcessStatus::Exited);
    CHECK(result.exitCode == 0);
    CHECK(result.output == Echoed(values));
}

TEST_CASE("PlatformProcess: a program in a folder with spaces and non ASCII characters")
{
    const ScopedTempDirectory temp;
    const std::filesystem::path copy = temp.GetPath() / Probe().filename();
    REQUIRE(std::filesystem::copy_file(Probe(), copy));
    const std::vector<std::string> arguments = {"exit", "7"};
    const ProcessResult result = PlatformProcess::Run(copy, arguments, 30s);
    CHECK(result.status == ProcessStatus::Exited);
    CHECK(result.exitCode == 7);
}

TEST_CASE("PlatformProcess: more output than a pipe holds, from both streams")
{
    constexpr std::size_t kBytes = 8u * 1024 * 1024;
    const ProcessResult result = RunProbe({"large", std::to_string(kBytes)});
    CHECK(result.status == ProcessStatus::Exited);
    CHECK(result.output.size() == kBytes);
    CHECK(result.output.find_first_not_of('x') == std::string::npos);
}

TEST_CASE("PlatformProcess: the standard input is empty")
{
    const ProcessResult result = RunProbe({"stdin"});
    CHECK(result.status == ProcessStatus::Exited);
    CHECK(result.output == "-1");
}

TEST_CASE("PlatformProcess: a process that takes too long is terminated, and keeps what it wrote")
{
    const auto start = std::chrono::steady_clock::now();
    const ProcessResult result = RunProbe({"sleep", "60000"}, 2s);
    CHECK(result.status == ProcessStatus::TimedOut);
    CHECK(result.output == "started");
    CHECK(std::chrono::steady_clock::now() - start < 30s);
}

TEST_CASE("PlatformProcess: a process that fails on its own")
{
    const ProcessResult result = RunProbe({"crash"});
    // Windows has no signals.
    const bool isExpected = result.status == ProcessStatus::Crashed ||
                            (result.status == ProcessStatus::Exited && result.exitCode != 0);
    CHECK(isExpected);
    CHECK(result.output == "crashing");
}

TEST_CASE("PlatformProcess: what cannot be run is not started, with the reason")
{
    const ScopedTempDirectory temp;
    const ProcessResult result = PlatformProcess::Run(temp.GetPath() / "missing", {}, 5s);
    CHECK(result.status == ProcessStatus::NotStarted);
    CHECK_FALSE(result.output.empty());
    CHECK(PlatformProcess::Run(temp.GetPath(), {}, 5s).status == ProcessStatus::NotStarted);
    // Not searched for in PATH.
    CHECK(PlatformProcess::Run("cmake", {}, 5s).status == ProcessStatus::NotStarted);
    const std::vector<std::string> arguments = {std::string("a\0b", 3)};
    CHECK(PlatformProcess::Run(Probe(), arguments, 5s).status == ProcessStatus::NotStarted);
}

TEST_CASE("PlatformProcess: several at once do not keep each other's pipes open")
{
    // A short process started while long ones run would seem to never end if they had its pipe.
    constexpr int kShortCount = 32;
    std::vector<std::thread> threads;
    std::vector<ProcessResult> longResults(4);
    for (ProcessResult& result : longResults)
    {
        threads.emplace_back([&result] { result = RunProbe({"sleep", "8000"}); });
    }
    std::vector<ProcessResult> shortResults(kShortCount);
    const auto start = std::chrono::steady_clock::now();
    std::vector<std::thread> shortThreads;
    for (int i = 0; i < kShortCount; ++i)
    {
        shortThreads.emplace_back(
            [&shortResults, i] { shortResults[i] = RunProbe({"echo", std::to_string(i)}); });
    }
    for (std::thread& thread : shortThreads)
    {
        thread.join();
    }
    CHECK(std::chrono::steady_clock::now() - start < 6s);
    for (std::thread& thread : threads)
    {
        thread.join();
    }
    for (int i = 0; i < kShortCount; ++i)
    {
        CHECK(shortResults[i].output == Echoed({std::to_string(i)}));
    }
    for (const ProcessResult& result : longResults)
    {
        CHECK(result.status == ProcessStatus::Exited);
        CHECK(result.output == "started");
    }
}

TEST_CASE("PlatformProcess: lines arrive while it runs, and it can be cancelled")
{
    std::atomic<bool> isCancelled{false};
    std::vector<std::string> lines;
    reality::core::ProcessRunOptions options;
    options.m_timeout = 30s;
    options.m_isCancelled = &isCancelled;
    options.m_onLine = [&](std::string_view line) {
        lines.emplace_back(line);
        isCancelled = true;
    };
    const std::vector<std::string> arguments = {"lines", "30000"};
    const auto started = std::chrono::steady_clock::now();
    const ProcessResult result = PlatformProcess::Run(Probe(), arguments, options);
    CHECK(result.status == ProcessStatus::Cancelled);
    CHECK(std::chrono::steady_clock::now() - started < 10s);
    REQUIRE(lines.size() >= 1);
    CHECK(lines.front() == "first");
    CHECK(PlatformProcess::Run(Probe(), arguments, options).status == ProcessStatus::Cancelled);
}
