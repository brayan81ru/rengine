#include "ScopedAssertRecorder.h"

#include <RealityCore/CVar/CVar.h>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace reality::core;

TEST_CASE("CVar callbacks: one call per change, only inside DispatchChanges")
{
    CVarRegistry registry;
    CVar<std::int32_t> cvar("t.Value", 1, "", CVarFlags::None, registry);
    std::vector<std::int32_t> seen;
    const CVarSubscription subscription = registry.Subscribe(
        cvar, [&](const ICVar& changed) { seen.push_back(std::get<std::int32_t>(changed.GetValue())); });

    registry.DispatchChanges();
    CHECK(seen.empty());

    cvar.Set(2);
    CHECK(cvar.Get() == 2);
    CHECK(seen.empty());
    registry.DispatchChanges();
    registry.DispatchChanges();
    CHECK(seen == std::vector<std::int32_t>{2});

    cvar.Set(3);
    cvar.Set(4);
    registry.DispatchChanges();
    CHECK(seen == std::vector<std::int32_t>{2, 4});

    // Back to the dispatched value, same value again and a shadowed layer: no change.
    cvar.Set(5);
    cvar.Set(4);
    registry.DispatchChanges();
    cvar.Set(4);
    cvar.Set(9, CVarLayer::User);
    registry.DispatchChanges();
    CHECK(seen.size() == 2u);

    registry.Clear("t.Value", CVarLayer::Runtime);
    registry.DispatchChanges();
    CHECK(seen == std::vector<std::int32_t>{2, 4, 9});
}

TEST_CASE("CVar callbacks: work for every type and every subscriber")
{
    CVarRegistry registry;
    CVar<bool> flag("t.Bool", false, "", CVarFlags::None, registry);
    CVar<float> scale("t.Float", 0.0f, "", CVarFlags::None, registry);
    CVar<std::string> name("t.String", "a", "", CVarFlags::None, registry);
    int flagCalls = 0;
    int scaleCalls = 0;
    int nameCalls = 0;
    const CVarSubscription a = registry.Subscribe(flag, [&](const ICVar&) { ++flagCalls; });
    const CVarSubscription b = registry.Subscribe(flag, [&](const ICVar&) { ++flagCalls; });
    const CVarSubscription c = registry.Subscribe(scale, [&](const ICVar&) { ++scaleCalls; });
    const CVarSubscription d = registry.Subscribe(name, [&](const ICVar&) { ++nameCalls; });

    flag.Set(true);
    scale.Set(1.5f);
    name.Set("b");
    registry.DispatchChanges();

    CHECK(flagCalls == 2);
    CHECK(scaleCalls == 1);
    CHECK(nameCalls == 1);
}

TEST_CASE("CVar callbacks: a set from a callback is notified in the next dispatch")
{
    CVarRegistry registry;
    CVar<std::int32_t> cvar("t.Value", 0, "", CVarFlags::None, registry);
    int calls = 0;
    const CVarSubscription subscription = registry.Subscribe(cvar, [&](const ICVar&) {
        ++calls;
        if (cvar.Get() < 3)
        {
            cvar.Set(cvar.Get() + 1);
        }
    });

    cvar.Set(1);
    registry.DispatchChanges();
    CHECK(calls == 1);
    registry.DispatchChanges();
    registry.DispatchChanges();
    registry.DispatchChanges();
    CHECK(calls == 3);
    CHECK(cvar.Get() == 3);
}

TEST_CASE("CVar callbacks: may destroy their own or other subscriptions and create new ones")
{
    CVarRegistry registry;
    CVar<std::int32_t> cvar("t.Value", 0, "", CVarFlags::None, registry);
    std::optional<CVarSubscription> own;
    std::optional<CVarSubscription> victim;
    CVarSubscription created;
    int ownCalls = 0;
    int victimCalls = 0;
    int createdCalls = 0;
    // The captured string must survive the destruction of the subscription that owns it.
    own = registry.Subscribe(cvar, [&, text = std::string(64, 'x')](const ICVar&) {
        own.reset();
        victim.reset();
        created = registry.Subscribe(cvar, [&](const ICVar&) { ++createdCalls; });
        ownCalls += text.size() == 64u ? 1 : 0;
    });
    victim = registry.Subscribe(cvar, [&](const ICVar&) { ++victimCalls; });

    cvar.Set(1);
    registry.DispatchChanges();
    CHECK(ownCalls == 1);
    CHECK(victimCalls == 0);
    CHECK(createdCalls == 0);

    cvar.Set(2);
    registry.DispatchChanges();
    CHECK(ownCalls == 1);
    CHECK(createdCalls == 1);
}

TEST_CASE("CVar callbacks: a nested DispatchChanges asserts and does nothing")
{
    const ScopedAssertRecorder asserts;
    CVarRegistry registry;
    CVar<std::int32_t> cvar("t.Value", 0, "", CVarFlags::None, registry);
    int calls = 0;
    const CVarSubscription subscription = registry.Subscribe(cvar, [&](const ICVar&) {
        ++calls;
        cvar.Set(2);
        registry.DispatchChanges();
    });

    cvar.Set(1);
    registry.DispatchChanges();

    CHECK(calls == 1);
    CHECK(asserts.GetCount() == 1u);
}

TEST_CASE("CVar callbacks: moving and resetting subscriptions")
{
    CVarRegistry registry;
    CVar<std::int32_t> cvar("t.Value", 0, "", CVarFlags::None, registry);
    int calls = 0;
    CVarSubscription first = registry.Subscribe(cvar, [&](const ICVar&) { ++calls; });
    CVarSubscription second = std::move(first);
    CVarSubscription third;
    third = std::move(second);
    first.Reset();

    cvar.Set(1);
    registry.DispatchChanges();
    CHECK(calls == 1);

    third.Reset();
    cvar.Set(2);
    registry.DispatchChanges();
    CHECK(calls == 1);
}

TEST_CASE("CVar callbacks: destroying the CVar drops pending notifications and captures safely")
{
    CVarRegistry registry;
    CVar<std::int32_t> other("t.Other", 0, "", CVarFlags::None, registry);
    int calls = 0;
    CVarSubscription subscription;
    {
        CVar<std::int32_t> cvar("t.Value", 0, "", CVarFlags::None, registry);
        // A captured object that uses the registry when destroyed must not deadlock.
        auto inner = std::make_shared<CVarSubscription>(registry.Subscribe(other, [](const ICVar&) {}));
        subscription = registry.Subscribe(cvar, [&calls, inner](const ICVar&) { ++calls; });
        cvar.Set(1);
    }
    registry.DispatchChanges();
    subscription.Reset();
    CHECK(calls == 0);
}
