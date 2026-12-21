#include <RealityCore/CVar/CVar.h>

#include <doctest/doctest.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace reality::core;

TEST_CASE("CVar threads: concurrent readers and writers while the owner dispatches")
{
    constexpr int kWrites = 20000;
    CVarRegistry registry;
    CVar<std::int32_t> number("t.Number", 0, "", CVarFlags::None, registry);
    CVar<std::string> text("t.String", std::string(40, 'a'), "", CVarFlags::None, registry);
    const std::thread::id owner = std::this_thread::get_id();
    int calls = 0;
    bool isOwnerThread = true;
    const auto callback = [&](const ICVar&) {
        ++calls;
        isOwnerThread = isOwnerThread && std::this_thread::get_id() == owner;
    };
    const CVarSubscription a = registry.Subscribe(number, callback);
    const CVarSubscription b = registry.Subscribe(text, callback);

    std::atomic<int> running{4};
    std::atomic<int> torn{0};
    std::vector<std::thread> threads;
    threads.emplace_back([&] {
        for (int i = 1; i <= kWrites; ++i)
        {
            number.Set(i);
        }
        --running;
    });
    threads.emplace_back([&] {
        for (int i = 0; i < kWrites; ++i)
        {
            registry.SetFromText("t.String", std::string(40, i % 2 == 0 ? 'b' : 'c'), CVarLayer::Runtime);
        }
        --running;
    });
    for (int reader = 0; reader < 2; ++reader)
    {
        threads.emplace_back([&] {
            for (int i = 0; i < kWrites; ++i)
            {
                const std::string value = text.Get();
                torn += value != std::string(40, value.front()) ? 1 : 0;
                torn += number.Get() < 0 ? 1 : 0;
                static_cast<void>(registry.GetLayer(CVarLayer::Runtime));
            }
            --running;
        });
    }

    int dispatches = 0;
    while (running.load() > 0)
    {
        registry.DispatchChanges();
        ++dispatches;
    }
    for (std::thread& thread : threads)
    {
        thread.join();
    }
    registry.DispatchChanges();

    CHECK(number.Get() == kWrites);
    CHECK(torn.load() == 0);
    CHECK(isOwnerThread);
    CHECK(calls > 0);
    CHECK(calls <= 2 * (dispatches + 1));
    const int settled = calls;
    registry.DispatchChanges();
    CHECK(calls == settled);
}

TEST_CASE("CVar threads: registration, replacement and dispatch at the same time")
{
    constexpr int kRounds = 500;
    static const char* const kNames[] = {"t.A", "t.B", "t.C", "t.D"};
    CVarRegistry registry;
    CVar<std::int32_t> shared("t.Shared", 0, "", CVarFlags::None, registry);
    int calls = 0;
    const CVarSubscription subscription = registry.Subscribe(shared, [&](const ICVar&) { ++calls; });
    std::atomic<int> running{4};
    std::vector<std::thread> threads;
    for (const char* name : kNames)
    {
        threads.emplace_back([&, name] {
            const std::vector<CVarAssignment> assignments = {{name, "1"}, {"t.Shared", "7"}};
            for (int i = 0; i < kRounds; ++i)
            {
                const CVar<std::int32_t> local(name, 0, "", CVarFlags::None, registry);
                registry.ReplaceLayer(CVarLayer::Project, assignments);
                registry.Set(name, CVarValue(i), CVarLayer::Runtime);
                static_cast<void>(registry.GetAll().size());
            }
            --running;
        });
    }
    while (running.load() > 0)
    {
        registry.DispatchChanges();
    }
    for (std::thread& thread : threads)
    {
        thread.join();
    }
    registry.DispatchChanges();

    CHECK(shared.Get() == 7);
    CHECK(calls == 1);
    CHECK(registry.GetAll().size() == 1u);
}
