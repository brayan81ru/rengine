#include "MemoryLogSink.h"
#include "ScopedLogSink.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Config/CVarCommandLine.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace reality::core;

namespace
{

using Arguments = std::vector<std::string>;
using Indices = std::vector<std::size_t>;

} // namespace

TEST_CASE("CVarCommandLine: pairs are split at the first '=' and nothing is trimmed")
{
    CVarRegistry registry;
    CVar<std::int32_t> size("t.Size", 1, "", CVarFlags::None, registry);
    CVar<std::string> text("t.Text", "a", "", CVarFlags::None, registry);
    CVar<std::string> empty("t.Empty", "a", "", CVarFlags::None, registry);
    CVar<std::string> quoted("t.Quoted", "a", "", CVarFlags::None, registry);

    const Arguments arguments = {"--cvar",  "t.Size=64",        "--other", "t.Size=1", "file name",
                                 "--cvar",  "t.Text= x=y ",     "--cvar",  "t.Empty=", "--cvar",
                                 "t.Quoted=\"ñandú 日本 🎮\"", "--cvars", "--CVar"};
    CHECK(CVarCommandLine::Load(arguments, registry).empty());
    CHECK(size.Get() == 64);
    CHECK(text.Get() == " x=y ");
    CHECK(empty.Get().empty());
    CHECK(quoted.Get() == "\"ñandú 日本 🎮\"");
    CHECK(registry.GetActiveLayer("t.Size") == CVarLayer::CommandLine);
}

TEST_CASE("CVarCommandLine: the last valid pair of a name wins and the layer is replaced")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    CVarRegistry registry;
    CVar<std::int32_t> size("t.Size", 1, "", CVarFlags::None, registry);
    CVar<std::int32_t> other("t.Other", 1, "", CVarFlags::None, registry);
    other.Set(9, CVarLayer::CommandLine);

    const Arguments arguments = {"--cvar", "t.Size=2", "--cvar", "t.Size=3", "--cvar", "t.Size=many"};
    CHECK(CVarCommandLine::Load(arguments, registry).empty());
    CHECK(size.Get() == 3);
    CHECK(other.Get() == 1);
    CHECK(sink->m_entries.size() == 1u); // The invalid value, logged by the registry.

    CHECK(CVarCommandLine::Load(Arguments{"--unrelated"}, registry).empty());
    CHECK(size.Get() == 1);
    CHECK(registry.GetLayer(CVarLayer::CommandLine).empty());
}

TEST_CASE("CVarCommandLine: malformed options are logged, skipped and reported")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    CVarRegistry registry;
    CVar<std::int32_t> first("t.First", 0, "", CVarFlags::None, registry);
    CVar<std::int32_t> last("t.Last", 0, "", CVarFlags::None, registry);
    CVar<std::string> text("t.Text", "a", "", CVarFlags::None, registry);

    const Arguments arguments = {
        "--cvar",           "t.First=1",                      // 0
        "--cvar",           "t.NoSeparator",                  // 2: no '='.
        "--cvar",           "=5",                             // 4: empty name.
        "--cvar",           "",                               // 6
        "--cvar",           "t.Text=\xC0\xAF",                // 8: overlong, not UTF-8.
        "--cvar=t.First=7",                                   // 10: joined form.
        "--cvar",                                             // 11: followed by an option.
        "--cvar",           "t.Last=2",                       // 12
        "--cvar",           "--cvar=t.Last=8",                // 14 and 15
        "--cvar",           "--verbose",                      // 16
        "--cvar"};                                            // 18: at the end.
    CHECK(CVarCommandLine::Load(arguments, registry) == Indices{2, 4, 6, 8, 10, 11, 14, 15, 16, 18});
    CHECK(first.Get() == 1);
    CHECK(last.Get() == 2);
    CHECK(text.Get() == "a");
    CHECK(sink->m_entries.size() == 10u);
    CHECK(registry.GetLayer(CVarLayer::CommandLine).size() == 2u);
}

TEST_CASE("CVarCommandLine: pairs refused by the registry are not reported as malformed")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scoped(sink);
    CVarRegistry registry;
    CVar<std::int32_t> size("t.Size", 1, "", CVarFlags::None, registry);

    const Arguments arguments = {"--cvar", "bad name=1", "--cvar", " t.Size=2", "--cvar", "t.Size= 3",
                                 "--cvar", "t.Later=4"};
    CHECK(CVarCommandLine::Load(arguments, registry).empty());
    CHECK(size.Get() == 1);
    CHECK(sink->m_entries.size() == 3u);

    // An unknown name waits for its CVar.
    const CVar<std::int32_t> later("t.Later", 0, "", CVarFlags::None, registry);
    CHECK(later.Get() == 4);
}
