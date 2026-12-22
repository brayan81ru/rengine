#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityEngine/Scene/FrameClock.h>

#include <doctest/doctest.h>

#include <chrono>
#include <string_view>

using namespace reality::engine;
using reality::core::CVarLayer;
using reality::core::CVarRegistry;
using reality::core::CVarSetResult;
using namespace std::chrono_literals;

namespace
{

// Clears the Runtime value when it goes away.
struct ScopedTimeCVar
{
    ScopedTimeCVar(std::string_view cvarName, std::string_view value)
        : name(cvarName)
    {
        REQUIRE(CVarRegistry::Get().SetFromText(name, value, CVarLayer::Runtime) == CVarSetResult::Applied);
    }
    ~ScopedTimeCVar() { CVarRegistry::Get().Clear(name, CVarLayer::Runtime); }

    std::string_view name;
};

} // namespace

TEST_CASE("FrameClock: first frame, limit, skip and time going backwards")
{
    FrameClock clock;
    const FrameClock::TimePoint start{};

    FrameTime time = clock.Tick(start + 100s);
    CHECK(time.number == 1);
    CHECK(time.delta == 0.0f);
    CHECK(time.unscaledDelta == 0.0f);

    time = clock.Tick(start + 100s + 16ms);
    CHECK(time.delta == doctest::Approx(0.016f));
    CHECK(time.elapsed == doctest::Approx(0.016));

    time = clock.Tick(start + 200s); // Longer than sys.Time.MaxDelta.
    CHECK(time.delta == doctest::Approx(0.1f));

    time = clock.Tick(start + 150s);
    CHECK(time.number == 4);
    CHECK(time.delta == 0.0f);

    time = clock.Tick(start + 200s + 10ms); // From the latest instant seen, not from the one that went back.
    CHECK(time.delta == doctest::Approx(0.01f));

    const double elapsed = time.elapsed;
    clock.Skip();
    time = clock.Tick(start + 500s);
    CHECK(time.number == 6);
    CHECK(time.delta == 0.0f);
    CHECK(time.elapsed == elapsed);
}

TEST_CASE("FrameClock follows its CVars")
{
    FrameClock clock;
    const FrameClock::TimePoint start{};
    clock.Tick(start);
    {
        const ScopedTimeCVar scale("sys.Time.Scale", "0");
        const FrameTime time = clock.Tick(start + 20ms);
        CHECK(time.delta == 0.0f);
        CHECK(time.unscaledDelta == doctest::Approx(0.02f));
        CHECK(time.elapsed == 0.0);
    }
    {
        const ScopedTimeCVar scale("sys.Time.Scale", "2");
        CHECK(clock.Tick(start + 40ms).delta == doctest::Approx(0.04f));
    }
    {
        const ScopedTimeCVar scale("sys.Time.Scale", "-1");
        CHECK(clock.Tick(start + 60ms).delta == 0.0f);
    }
    {
        const ScopedTimeCVar maxDelta("sys.Time.MaxDelta", "-1");
        CHECK(clock.Tick(start + 80ms).unscaledDelta == 0.0f);
    }
}
