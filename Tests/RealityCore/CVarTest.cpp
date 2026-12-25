#include "AllocationCounter.h"
#include "MemoryLogSink.h"
#include "ScopedAssertRecorder.h"
#include "ScopedLogSink.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarText.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace reality::core;

TEST_CASE("CVar: each type exposes its metadata, default and value")
{
    CVarRegistry registry;
    CVar<bool> flag("t.Bool", true, "a bool", CVarFlags::None, registry);
    CVar<std::int32_t> count("t.Int", 7, "an int", CVarFlags::None, registry);
    CVar<float> scale("t.Float", 0.5f, "a float", CVarFlags::None, registry);
    CVar<std::string> name("t.String", "abc", "a string", CVarFlags::None, registry);

    CHECK(flag.Get());
    CHECK(count.Get() == 7);
    CHECK(scale.Get() == 0.5f);
    CHECK(name.Get() == "abc");
    CHECK(flag.GetType() == CVarType::Bool);
    CHECK(count.GetType() == CVarType::Int);
    CHECK(scale.GetType() == CVarType::Float);
    CHECK(name.GetType() == CVarType::String);
    CHECK(name.GetName() == "t.String");
    CHECK(name.GetHelp() == "a string");

    CHECK(flag.Set(false) == CVarSetResult::Applied);
    CHECK(count.Set(9) == CVarSetResult::Applied);
    CHECK(scale.Set(2.0f) == CVarSetResult::Applied);
    CHECK(name.Set("xyz") == CVarSetResult::Applied);
    CHECK_FALSE(flag.Get());
    CHECK(count.Get() == 9);
    CHECK(scale.Get() == 2.0f);
    CHECK(name.Get() == "xyz");
    CHECK(std::get<std::int32_t>(count.GetValue()) == 9);
    CHECK(std::get<std::int32_t>(count.GetDefaultValue()) == 7);

    CHECK(registry.Find("t.Int") == &count);
    CHECK(registry.Find("t.int") == nullptr);
    const std::vector<const ICVar*> all = registry.GetAll();
    REQUIRE(all.size() == 4u);
    CHECK(all[0] == &flag);
    CHECK(all[3] == &name);
}

TEST_CASE("CVar: the highest layer present wins and clearing it reveals the one below")
{
    CVarRegistry registry;
    CVar<std::int32_t> cvar("t.Layers", 1, "", CVarFlags::None, registry);

    CHECK(cvar.Set(4, CVarLayer::User) == CVarSetResult::Applied);
    CHECK(cvar.Set(2, CVarLayer::Project) == CVarSetResult::Shadowed);
    CHECK(cvar.Set(3, CVarLayer::Scalability) == CVarSetResult::Shadowed);
    CHECK(cvar.Get() == 4);
    CHECK(cvar.Set(5, CVarLayer::CommandLine) == CVarSetResult::Applied);
    CHECK(cvar.Set(6) == CVarSetResult::Applied);
    CHECK(cvar.Get() == 6);
    CHECK(registry.GetActiveLayer("t.Layers") == CVarLayer::Runtime);

    CHECK(registry.Clear("t.Layers", CVarLayer::User) == CVarSetResult::Shadowed);
    CHECK(registry.Clear("t.Layers", CVarLayer::Runtime) == CVarSetResult::Applied);
    CHECK(cvar.Get() == 5);
    CHECK(registry.Clear("t.Layers", CVarLayer::CommandLine) == CVarSetResult::Applied);
    CHECK(cvar.Get() == 3);
    registry.Clear("t.Layers", CVarLayer::Scalability);
    registry.Clear("t.Layers", CVarLayer::Project);
    CHECK(cvar.Get() == 1);
    CHECK(registry.GetActiveLayer("t.Layers") == CVarLayer::Default);
}

TEST_CASE("CVar: wrong names, types, texts, layers and flags are refused")
{
    CVarRegistry registry;
    CVar<std::int32_t> count("t.Int", 1, "", CVarFlags::None, registry);
    CVar<float> scale("t.Float", 1.0f, "", CVarFlags::None, registry);
    CVar<std::int32_t> startup("t.Startup", 1, "", CVarFlags::StartupOnly, registry);

    CHECK(registry.Set("t.Missing", CVarValue(2), CVarLayer::Runtime) == CVarSetResult::NotFound);
    CHECK(registry.SetFromText("t.Missing", "2", CVarLayer::Runtime) == CVarSetResult::NotFound);
    CHECK(registry.Clear("t.Missing", CVarLayer::Runtime) == CVarSetResult::NotFound);
    CHECK_FALSE(registry.GetActiveLayer("t.Missing").has_value());

    CHECK(registry.Set("t.Int", CVarValue(2.0f), CVarLayer::Runtime) == CVarSetResult::InvalidValue);
    CHECK(registry.SetFromText("t.Int", "2x", CVarLayer::Runtime) == CVarSetResult::InvalidValue);
    CHECK(scale.Set(std::numeric_limits<float>::infinity()) == CVarSetResult::InvalidValue);
    CHECK(scale.Set(std::numeric_limits<float>::quiet_NaN()) == CVarSetResult::InvalidValue);
    CHECK(count.Set(2, CVarLayer::Default) == CVarSetResult::Rejected);
    CHECK(registry.Clear("t.Int", CVarLayer::Default) == CVarSetResult::Rejected);
    CHECK(count.Get() == 1);
    CHECK(scale.Get() == 1.0f);

    CHECK(startup.Set(2) == CVarSetResult::Rejected);
    CHECK(registry.SetFromText("t.Startup", "2", CVarLayer::Runtime) == CVarSetResult::Rejected);
    CHECK(startup.Set(3, CVarLayer::User) == CVarSetResult::Applied);
    CHECK(startup.Get() == 3);
}

TEST_CASE("CVar: -0.0 replaces 0.0")
{
    CVarRegistry registry;
    CVar<float> cvar("t.Zero", 0.0f, "", CVarFlags::None, registry);

    cvar.Set(-0.0f);

    CHECK(CVarText::Format(cvar.GetValue()) == "-0");
}

TEST_CASE("CVar: ReplaceLayer sets the listed values, clears the rest and keeps unknown names")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);
    CVarRegistry registry;
    CVar<std::int32_t> first("t.First", 1, "", CVarFlags::None, registry);
    CVar<std::int32_t> second("t.Second", 2, "", CVarFlags::None, registry);
    second.Set(20, CVarLayer::User);

    const std::vector<CVarAssignment> assignments = {
        {"t.First", "10"}, {"t.First", "11"}, {"t.First", "bad"}, {"t.Later", "5"}, {"not valid", "1"}};
    registry.ReplaceLayer(CVarLayer::User, assignments);

    CHECK(first.Get() == 11);
    CHECK(second.Get() == 2);
    CHECK(sink->m_entries.size() == 2u);
    const std::vector<CVarAssignment> layer = registry.GetLayer(CVarLayer::User);
    REQUIRE(layer.size() == 2u);
    CHECK(layer[0].m_name == "t.First");
    CHECK(layer[0].m_value == "11");
    CHECK(layer[1].m_name == "t.Later");
    CHECK(layer[1].m_value == "5");

    CVar<std::int32_t> later("t.Later", 3, "", CVarFlags::None, registry);
    CHECK(later.Get() == 5);
    CHECK(registry.GetActiveLayer("t.Later") == CVarLayer::User);
    CHECK(registry.GetLayer(CVarLayer::User).size() == 2u);

    registry.ReplaceLayer(CVarLayer::User, {});
    CHECK(first.Get() == 1);
    CHECK(later.Get() == 3);
    CHECK(registry.GetLayer(CVarLayer::User).empty());
}

TEST_CASE("CVar: a pending value that does not fit the type is logged and dropped")
{
    const auto sink = std::make_shared<MemoryLogSink>();
    const ScopedLogSink scope(sink);
    CVarRegistry registry;
    const std::vector<CVarAssignment> assignments = {{"t.Later", "abc"}};
    registry.ReplaceLayer(CVarLayer::Project, assignments);

    CVar<std::int32_t> later("t.Later", 3, "", CVarFlags::None, registry);

    CHECK(later.Get() == 3);
    CHECK(sink->m_entries.size() == 1u);
    CHECK(registry.GetLayer(CVarLayer::Project).empty());
}

TEST_CASE("CVar: duplicated and malformed names assert and are not registered")
{
    const ScopedAssertRecorder asserts;
    CVarRegistry registry;
    CVar<std::int32_t> original("t.Name", 1, "", CVarFlags::None, registry);
    {
        CVar<std::int32_t> duplicate("t.Name", 2, "", CVarFlags::None, registry);
        CVar<bool> empty("", true, "", CVarFlags::None, registry);
        CVar<bool> dots("t..Name", true, "", CVarFlags::None, registry);
        CVar<bool> space("t.Na me", true, "", CVarFlags::None, registry);
        CHECK(asserts.GetCount() == 4u);
        CHECK(duplicate.Set(50) == CVarSetResult::NotFound);
        CHECK(original.Get() == 1);
        CHECK(registry.GetAll().size() == 1u);
    }
    CHECK(registry.Find("t.Name") == &original);
}

TEST_CASE("CVar: destroying a CVar drops it and its Runtime value")
{
    CVarRegistry registry;
    {
        CVar<std::int32_t> cvar("t.Temporary", 1, "", CVarFlags::None, registry);
        cvar.Set(2);
    }
    CHECK(registry.Find("t.Temporary") == nullptr);
    CHECK(registry.GetLayer(CVarLayer::Runtime).empty());
    CVar<std::int32_t> again("t.Temporary", 1, "", CVarFlags::None, registry);
    CHECK(again.Get() == 1);
}

TEST_CASE("CVar: the values of a destroyed CVar wait for the name, except the Runtime one")
{
    CVarRegistry registry;
    {
        CVar<float> cvar("t.Kept", 0.0f, "", CVarFlags::None, registry);
        cvar.Set(1.0f, CVarLayer::Project);
        cvar.Set(2.0f, CVarLayer::Scalability);
        cvar.Set(0.1f, CVarLayer::User);
        cvar.Set(-0.0f, CVarLayer::CommandLine);
        cvar.Set(5.0f, CVarLayer::Runtime);
    }
    CHECK(registry.GetLayer(CVarLayer::Runtime).empty());
    CHECK(registry.GetLayer(CVarLayer::Default).empty());
    REQUIRE(registry.GetLayer(CVarLayer::User).size() == 1u);
    CHECK(registry.GetLayer(CVarLayer::User)[0].m_name == "t.Kept");

    CVar<float> again("t.Kept", 0.0f, "", CVarFlags::None, registry);
    CHECK(registry.GetActiveLayer("t.Kept") == CVarLayer::CommandLine);
    CHECK(CVarText::Format(again.GetValue()) == "-0");
    registry.Clear("t.Kept", CVarLayer::CommandLine);
    CHECK(again.Get() == 0.1f);
    registry.Clear("t.Kept", CVarLayer::User);
    CHECK(again.Get() == 2.0f);
    registry.Clear("t.Kept", CVarLayer::Scalability);
    CHECK(again.Get() == 1.0f);
}

TEST_CASE("CVar: reading, writing and dispatching numbers does not allocate")
{
    CVarRegistry registry;
    CVar<std::int32_t> cvar("t.Alloc", 0, "", CVarFlags::None, registry);
    int calls = 0;
    const CVarSubscription subscription = registry.Subscribe(cvar, [&](const ICVar&) { ++calls; });
    cvar.Set(1);
    registry.DispatchChanges();

    const std::size_t before = AllocationCounter::GetCount();
    int sum = 0;
    for (int i = 2; i < 100; ++i)
    {
        cvar.Set(i);
        sum += cvar.Get();
        registry.DispatchChanges();
        registry.DispatchChanges();
    }
    CHECK(AllocationCounter::GetCount() == before);
    CHECK(sum > 0);
    CHECK(calls == 99);
}

TEST_CASE("CVar: the range is optional and Set does not clamp to it")
{
    CVarRegistry registry;
    CVar<float> plain("t.Plain", 1.0f, "", CVarFlags::None, registry);
    CVar<float> ranged("t.Ranged", 1.0f, "", CVarFlags::None, {.m_min = 0.0, .m_max = 2.0, .m_unit = "m"}, registry);

    CHECK(plain.GetRange() == nullptr);
    REQUIRE(ranged.GetRange() != nullptr);
    CHECK(ranged.GetRange()->m_max == 2.0);
    ranged.Set(5.0f);
    CHECK(ranged.Get() == 5.0f);
}
