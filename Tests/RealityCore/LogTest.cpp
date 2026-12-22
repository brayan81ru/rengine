#include "AllocationCounter.h"
#include "MemoryLogSink.h"
#include "ScopedLogSink.h"
#include "ScopedTempDirectory.h"

#include <RealityCore/Log/CoreLogCategories.h>
#include <RealityCore/Log/FileLogSink.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Log/LogCategoryRegistry.h>
#include <RealityCore/Log/LogFormatter.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Utf8.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cstdint>
#include <format>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

using namespace reality::core;

namespace
{

REALITY_DEFINE_LOG_CATEGORY(LogTestA, "TestA", Info);
REALITY_DEFINE_LOG_CATEGORY(LogTestB, "TestB", Trace);

// Counts records without storing them, so it never allocates.
class CountingSink final : public ILogSink
{
public:
    void Write(const LogRecord&) override { ++m_count; }
    void Flush() override {}

    int m_count = 0;
};

class ReentrantSink final : public ILogSink
{
public:
    void Write(const LogRecord&) override
    {
        ++m_count;
        REALITY_LOG(LogTestA, Error, "nested message from a sink (expected on stderr)");
        Logger::Get().Flush();
    }
    void Flush() override {}

    int m_count = 0;
};

class ThrowingSink final : public ILogSink
{
public:
    void Write(const LogRecord&) override { throw std::runtime_error("sink failure"); }
    void Flush() override { throw std::runtime_error("sink failure"); }
};

} // namespace

TEST_CASE("Log: records below the category level are dropped without evaluating arguments")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);
    int evaluations = 0;

    REALITY_LOG(LogTestA, Debug, "{}", ++evaluations);
    CHECK(evaluations == 0);
    CHECK(sink->m_entries.empty());

    REALITY_LOG(LogTestA, Info, "value {}", ++evaluations);
    CHECK(evaluations == 1);
    REQUIRE(sink->m_entries.size() == 1u);
    CHECK(sink->m_entries[0].m_message == "value 1");
    CHECK(sink->m_entries[0].m_level == LogLevel::Info);
}

TEST_CASE("Log: each category has its own runtime threshold")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);

    REALITY_LOG(LogTestA, Trace, "hidden");
    REALITY_LOG(LogTestB, Trace, "shown");
    LogTestA.SetMinLevel(LogLevel::Off);
    REALITY_LOG(LogTestA, Fatal, "hidden");
    LogTestA.SetMinLevel(LogLevel::Info);

    REQUIRE(sink->m_entries.size() == 1u);
    CHECK(sink->m_entries[0].m_category == "TestB");
    CHECK(sink->m_entries[0].m_message == "shown");
    CHECK(std::string(LogCore.GetName()) == "Core");
}

TEST_CASE("Log: UTF-8 and messages longer than the stack buffer are delivered whole")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);
    const std::string large(kLogStackBufferSize * 3, 'x');
    const std::string exact(kLogStackBufferSize, 'y');

    REALITY_LOG(LogTestA, Info, "{}", large);
    REALITY_LOG(LogTestA, Info, "{}", exact);
    REALITY_LOG(LogTestA, Info, "C++ ñ 日本 {{}}");

    REQUIRE(sink->m_entries.size() == 3u);
    CHECK(sink->m_entries[0].m_message == large);
    CHECK(sink->m_entries[1].m_message == exact);
    CHECK(sink->m_entries[2].m_message == "C++ ñ 日本 {}");
}

TEST_CASE("Log: errors flush the sinks")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);

    REALITY_LOG(LogTestA, Warning, "no flush");
    CHECK(sink->m_flushCount == 0);
    REALITY_LOG(LogTestA, Error, "flush");
    CHECK(sink->m_flushCount == 1);
}

TEST_CASE("Log: sinks can be added and removed")
{
    const auto first = std::make_shared<CountingSink>();
    const auto second = std::make_shared<CountingSink>();
    const ScopedLogSink scope(first);

    Logger::Get().AddSink(second);
    Logger::Get().AddSink(nullptr);
    REALITY_LOG(LogTestA, Info, "both");
    Logger::Get().RemoveSink(first.get());
    REALITY_LOG(LogTestA, Info, "second only");

    CHECK(first->m_count == 1);
    CHECK(second->m_count == 2);
}

TEST_CASE("Log: a sink that logs or throws neither deadlocks nor breaks the caller")
{
    const auto reentrant = std::make_shared<ReentrantSink>();
    const ScopedLogSink scope(std::make_shared<ThrowingSink>());
    Logger::Get().AddSink(reentrant);

    REALITY_LOG(LogTestA, Error, "outer");
    REALITY_LOG(LogTestA, Error, "outer again");

    CHECK(reentrant->m_count == 2);
}

TEST_CASE("Log: concurrent writers, level changes and sink changes lose and corrupt nothing")
{
    constexpr int kThreads = 8;
    constexpr int kMessages = 2000;
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);
    std::atomic<bool> done{false};

    std::thread mutator([&done] {
        while (!done.load())
        {
            const auto extra = std::make_shared<CountingSink>();
            Logger::Get().AddSink(extra);
            LogTestB.SetMinLevel(LogLevel::Debug);
            LogTestB.SetMinLevel(LogLevel::Trace);
            Logger::Get().RemoveSink(extra.get());
            std::this_thread::yield();
        }
    });
    std::vector<std::thread> writers;
    for (int thread = 0; thread < kThreads; ++thread)
    {
        writers.emplace_back([thread] {
            for (int message = 0; message < kMessages; ++message)
            {
                REALITY_LOG(LogTestA, Info, "thread {} message {}", thread, message);
            }
        });
    }
    for (std::thread& writer : writers)
    {
        writer.join();
    }
    done.store(true);
    mutator.join();

    REQUIRE(sink->m_entries.size() == static_cast<std::size_t>(kThreads * kMessages));
    std::set<std::string> messages;
    std::set<std::uint32_t> threadIndices;
    for (const auto& entry : sink->m_entries)
    {
        messages.insert(entry.m_message);
        threadIndices.insert(entry.m_threadIndex);
    }
    CHECK(threadIndices.size() == static_cast<std::size_t>(kThreads));
    for (int thread = 0; thread < kThreads; ++thread)
    {
        for (int message = 0; message < kMessages; ++message)
        {
            REQUIRE(messages.count(std::format("thread {} message {}", thread, message)) == 1u);
        }
    }
}

// Only integers and strings: the debug MSVC STL allocates while formatting floating point values.
TEST_CASE("Log: filtered and short messages do not allocate")
{
    const auto sink = std::make_shared<CountingSink>();
    const ScopedLogSink scope(sink);
    REALITY_LOG(LogTestA, Info, "warm up {}", 0);

    const std::size_t before = AllocationCounter::GetCount();
    for (int frame = 0; frame < 100; ++frame)
    {
        REALITY_LOG(LogTestA, Debug, "filtered {}", frame);
        REALITY_LOG(LogTestA, Info, "frame {} in {}", frame, "Render");
    }
    const std::size_t after = AllocationCounter::GetCount();

    CHECK(after - before == 0u);
    CHECK(sink->m_count == 101);
}

TEST_CASE("Log: file sink writes formatted UTF-8 lines to a non ASCII path")
{
    const ScopedTempDirectory directory;
    const auto path = directory.GetPath() / "engine.log";
    {
        const auto sink = std::make_shared<FileLogSink>(path);
        REQUIRE(sink->IsOpen());
        const ScopedLogSink scope(sink);
        REALITY_LOG(LogTestA, Info, "hola ñ");
        REALITY_LOG(LogTestA, Error, "fallo");
    }

    const auto text = FileSystem::ReadText(path);
    REQUIRE(text.has_value());
    CHECK(text->find("[Info] [TestA] (T") != std::string::npos);
    CHECK(text->find("hola ñ\n") != std::string::npos);
    CHECK(text->find("fallo (") != std::string::npos);
    CHECK(text->find("LogTest.cpp:") != std::string::npos);
    CHECK_FALSE(FileLogSink(directory.GetPath() / "missing" / "engine.log").IsOpen());
}

TEST_CASE("Log: a record can carry an arbitrary file and line")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);
    // Runtime strings, as a script or data file location would be.
    const std::string file = "Scripts/Player ñ.cs";
    const std::string function = "Player.Update";

    Logger::Get().Submit(LogTestA, LogLevel::Error, SourceLocation{file, 4242, function}, "script failed");
    REALITY_LOG(LogTestA, Info, "native");
    const std::uint32_t expectedLine = __LINE__ - 1;

    REQUIRE(sink->m_entries.size() == 2u);
    CHECK(sink->m_entries[0].m_file == file);
    CHECK(sink->m_entries[0].m_line == 4242u);
    CHECK(sink->m_entries[0].m_function == function);
    CHECK(sink->m_entries[1].m_file.ends_with("LogTest.cpp"));
    CHECK(sink->m_entries[1].m_line == expectedLine);
    CHECK_FALSE(sink->m_entries[1].m_function.empty());

    std::string line;
    LogFormatter::AppendLine(LogRecord{.m_level = LogLevel::Error, .m_location = {file, 4242}}, line);
    CHECK(line.ends_with(" (Scripts/Player ñ.cs:4242)\n"));
}

TEST_CASE("Log: categories are enumerable and their level can be changed by name")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);

    CHECK(LogCategoryRegistry::Find("TestA") == &LogTestA);
    CHECK(LogCategoryRegistry::Find("Core") == &LogCore);
    CHECK(LogCategoryRegistry::Find("testa") == nullptr);
    CHECK(LogCategoryRegistry::Find("Test") == nullptr);
    CHECK_FALSE(LogCategoryRegistry::SetMinLevel("Missing", LogLevel::Off));

    std::multiset<std::string> names;
    LogCategoryRegistry::ForEach([&names](const LogCategory& category) { names.insert(category.GetName()); });
    CHECK(names.count("Core") == 1u);
    CHECK(names.count("TestA") == 1u);
    CHECK(names.count("TestB") == 1u);

    REQUIRE(LogCategoryRegistry::SetMinLevel("TestA", LogLevel::Error));
    REALITY_LOG(LogTestA, Warning, "hidden");
    REQUIRE(LogCategoryRegistry::SetMinLevel("TestA", LogLevel::Info));
    REALITY_LOG(LogTestA, Info, "shown");

    REQUIRE(sink->m_entries.size() == 1u);
    CHECK(sink->m_entries[0].m_message == "shown");
}

TEST_CASE("Log: a long message that cannot be allocated is truncated instead of throwing")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);
    sink->m_entries.reserve(1);
    // Two byte characters after one ASCII byte: the buffer limit falls inside a character.
    std::string large = "x";
    for (std::size_t index = 0; index < kLogStackBufferSize; ++index)
    {
        large += "ñ";
    }

    // The sink copies the message, so its allocation must stay below the threshold.
    AllocationCounter::FailAllocationsLargerThan(kLogStackBufferSize + 64);
    REALITY_LOG(LogTestA, Info, "{}", large);
    AllocationCounter::FailAllocationsLargerThan(0);

    static_assert(std::is_nothrow_invocable_v<decltype(&LogMessage<>), const LogCategory&, LogLevel,
                                              const SourceLocation&, std::format_string<>>);
    REQUIRE(sink->m_entries.size() == 1u);
    CHECK(sink->m_entries[0].m_message == large.substr(0, kLogStackBufferSize - 1));
    CHECK(Utf8::IsValid(sink->m_entries[0].m_message));
}
