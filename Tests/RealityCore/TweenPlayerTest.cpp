#include <RealityCore/Tween/TweenPlayer.h>

#include "AllocationCounter.h"
#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

using namespace reality::core;

namespace
{

ValueTweenDesc<float> Into(float& target, float from, float to)
{
    return {.m_set = [&target](const float& value) { target = value; }, .m_from = from, .m_to = to};
}

// One second of tween with a callback at each limit and one in the middle, which record their name and the value.
struct Recorder
{
    float m_value = -1.0f;
    std::string m_log;

    TweenSequence Build()
    {
        TweenSequence sequence;
        const auto record = [this](char name)
        { return [this, name] { m_log += name + std::to_string(static_cast<int>(m_value)) + ' '; }; };
        sequence.Append(1.0, Into(m_value, 0.0f, 10.0f));
        sequence.InsertCallback(0.0, record('a'));
        sequence.InsertCallback(0.5, record('b'));
        sequence.InsertCallback(1.0, record('c'));
        return sequence;
    }
};

} // namespace

TEST_CASE("TweenPlayer: the final value is exact whatever the time step")
{
    for (const double step : {0.1, 1.0 / 60.0, 0.3, 0.7, 1.0, 5.0, 1e300})
    {
        CAPTURE(step);
        TweenPlayer player;
        float value = -1.0f;
        TweenSequence sequence;
        ValueTweenDesc<float> desc = Into(value, 0.1f, 0.7f);
        desc.m_easing = Easing::ElasticOut;
        sequence.Append(1.0, std::move(desc));
        int completions = 0;
        const TweenHandle handle = player.Play(std::move(sequence), {.m_onComplete = [&] { ++completions; }});
        CHECK(value == -1.0f);
        player.Update(0.0);
        CHECK(value == 0.1f);
        for (int i = 0; i < 1000 && player.IsPlaying(handle); ++i)
        {
            player.Update(step);
        }
        CHECK(value == 0.7f);
        CHECK(completions == 1);
        CHECK(player.GetCount() == 0);
    }
}

TEST_CASE("TweenPlayer: callbacks see the state of their moment, once in each loop")
{
    const std::string restart = "a0 b5 c10 a0 b5 c10 a0 b5 c10 done";
    const std::string pingPong = "a0 b5 c10 c10 b5 a0 a0 b5 c10 done";
    for (const TweenLoopMode mode : {TweenLoopMode::Restart, TweenLoopMode::PingPong})
    {
        for (const double step : {0.0625, 0.25, 0.5, 1.0, 1.5, 3.0, 100.0})
        {
            CAPTURE(step);
            TweenPlayer player;
            Recorder recorder;
            const TweenHandle handle = player.Play(
                recorder.Build(),
                {.m_loopCount = 3, .m_loopMode = mode, .m_onComplete = [&] { recorder.m_log += "done"; }});
            player.Update(0.0);
            for (int i = 0; i < 100 && player.IsPlaying(handle); ++i)
            {
                player.Update(step);
            }
            CHECK(recorder.m_log == (mode == TweenLoopMode::Restart ? restart : pingPong));
            CHECK(recorder.m_value == 10.0f);
        }
    }
}

TEST_CASE("TweenPlayer: an even PingPong ends where it started")
{
    TweenPlayer player;
    float value = -1.0f;
    float snapped = -1.0f;
    TweenSequence sequence;
    sequence.Append(0.0, Into(snapped, 3.0f, 4.0f)).Append(1.0, Into(value, 2.0f, 8.0f));
    player.Play(std::move(sequence), {.m_loopCount = 2, .m_loopMode = TweenLoopMode::PingPong});
    player.Update(10.0);
    CHECK(value == 2.0f);
    CHECK(snapped == 3.0f);

    // Also what changes at the very end, and a sequence that lasts nothing.
    float last = -1.0f;
    TweenSequence ending;
    ending.Append(1.0, Into(value, 2.0f, 8.0f)).Append(0.0, Into(last, 5.0f, 6.0f));
    player.Play(std::move(ending), {.m_loopCount = 2, .m_loopMode = TweenLoopMode::PingPong});
    player.Update(1.0);
    CHECK(last == 6.0f);
    player.Update(10.0);
    CHECK(last == 5.0f);
    CHECK(value == 2.0f);

    TweenSequence instant;
    instant.Append(0.0, Into(last, 1.0f, 9.0f));
    player.Play(std::move(instant), {.m_loopCount = 4000000000u, .m_loopMode = TweenLoopMode::PingPong});
    player.Update(0.0);
    CHECK(last == 1.0f);
    CHECK(player.GetCount() == 0);
}

TEST_CASE("TweenPlayer: infinite loops, long updates and Complete")
{
    TweenPlayer player;
    Recorder recorder;
    int completions = 0;
    const TweenHandle handle = player.Play(
        recorder.Build(),
        {.m_loopCount = TweenPlayback::kInfiniteLoops, .m_onComplete = [&] { ++completions; }});
    player.Update(3.25);
    CHECK(recorder.m_log == "a0 b5 c10 a0 b5 c10 a0 b5 c10 a0 ");
    CHECK(recorder.m_value == 2.5f);
    recorder.m_log.clear();
    CHECK(player.Complete(handle));
    CHECK(recorder.m_log == "b5 c10 ");
    CHECK(recorder.m_value == 10.0f);
    CHECK(completions == 1);
    CHECK_FALSE(player.IsPlaying(handle));

    // Without callbacks, the loops in between are not played one by one.
    float value = 0.0f;
    TweenSequence sequence;
    sequence.Append(1e-9, Into(value, 0.0f, 1.0f));
    const TweenHandle endless =
        player.Play(std::move(sequence), {.m_loopCount = TweenPlayback::kInfiniteLoops});
    player.Update(1e300);
    CHECK(player.IsPlaying(endless));
    CHECK(value >= 0.0f);
    CHECK(value <= 1.0f);
}

TEST_CASE("TweenPlayer: many finite loops without callbacks end in the right state")
{
    for (const std::uint32_t loops : {1u, 2u, 7u, 8u, 1000000u, 4000000001u})
    {
        for (const TweenLoopMode mode : {TweenLoopMode::Restart, TweenLoopMode::PingPong})
        {
            for (const bool isCompleted : {false, true})
            {
                CAPTURE(loops);
                TweenPlayer player;
                float value = -1.0f;
                TweenSequence sequence;
                sequence.Append(0.001, Into(value, 2.0f, 8.0f));
                const TweenHandle handle = player.Play(std::move(sequence), {.m_loopCount = loops, .m_loopMode = mode});
                if (isCompleted)
                {
                    player.Complete(handle);
                }
                else
                {
                    player.Update(1e12);
                }
                CHECK(value == (mode == TweenLoopMode::PingPong && loops % 2 == 0 ? 2.0f : 8.0f));
                CHECK_FALSE(player.IsPlaying(handle));
            }
        }
    }
}

TEST_CASE("TweenPlayer: delay, speed and pause")
{
    TweenPlayer player;
    float value = -1.0f;
    TweenSequence sequence;
    sequence.Append(4.0, Into(value, 0.0f, 4.0f));
    const TweenHandle handle = player.Play(std::move(sequence), {.m_delay = 1.0, .m_speed = 2.0});
    player.Update(0.5);
    CHECK(value == -1.0f);
    player.Update(1.0);
    CHECK(value == 1.0f);
    CHECK(player.SetPaused(handle, true));
    player.Update(100.0);
    CHECK(value == 1.0f);
    CHECK(player.IsPlaying(handle));
    CHECK(player.SetPaused(handle, false));
    CHECK(player.SetSpeed(handle, 0.5));
    player.Update(1.0);
    CHECK(value == 1.5f);
    player.Update(100.0);
    CHECK(value == 4.0f);
}

TEST_CASE("TweenPlayer: getFrom chains where the previous tween ended, whatever the time step")
{
    for (const double step : {0.1, 0.9, 1.7, 10.0})
    {
        CAPTURE(step);
        TweenPlayer player;
        float value = 1.0f;
        std::vector<float> starts;
        const auto chained = [&](float to)
        {
            ValueTweenDesc<float> desc = Into(value, 0.0f, to);
            desc.m_getFrom = [&]
            {
                starts.push_back(value);
                return value;
            };
            return desc;
        };
        TweenSequence sequence;
        sequence.Append(1.0, chained(5.0f)).Append(1.0, chained(20.0f));
        sequence.Insert(1.5, 1.0, chained(2.0f)); // Starts halfway through the second one.
        player.Play(std::move(sequence));
        for (int i = 0; i < 100 && player.GetCount() > 0; ++i)
        {
            player.Update(step);
        }
        CHECK(starts == std::vector<float>{1.0f, 5.0f, 12.5f});
        CHECK(value == 2.0f);
    }
}

TEST_CASE("TweenPlayer: of tracks at once, the last one added wins")
{
    TweenPlayer player;
    float value = 0.0f;
    TweenSequence sequence;
    sequence.Append(2.0, Into(value, 0.0f, 2.0f)).Join(1.0, Into(value, 100.0f, 101.0f));
    player.Play(std::move(sequence));
    player.Update(0.5);
    CHECK(value == 100.5f);
    player.Update(0.5);
    CHECK(value == 101.0f);
    player.Update(0.5);
    CHECK(value == 1.5f);
}

TEST_CASE("TweenPlayer: Append, Join and Insert of sequences")
{
    TweenPlayer player;
    std::string log;
    const auto mark = [&log](char name) { return [&log, name] { log += name; }; };

    TweenSequence inner;
    inner.AppendCallback(mark('b')).AppendInterval(1.0).AppendCallback(mark('c'));
    TweenSequence parallel;
    parallel.AppendInterval(0.5).AppendCallback(mark('p'));

    TweenSequence sequence;
    sequence.AppendInterval(1.0).AppendCallback(mark('a'));
    sequence.Append(std::move(inner)).Join(std::move(parallel));
    sequence.AppendCallback(mark('d'));
    CHECK(sequence.GetDuration() == 2.0);
    CHECK(inner.GetDuration() == 0.0);

    player.Play(std::move(sequence));
    player.Update(1.0);
    CHECK(log == "ab");
    player.Update(0.5);
    CHECK(log == "abp");
    player.Update(0.5);
    CHECK(log == "abpcd");
    CHECK(player.GetCount() == 0);
}

TEST_CASE("TweenPlayer: sequences without duration")
{
    TweenPlayer player;
    int calls = 0;
    int completions = 0;
    TweenSequence sequence;
    sequence.AppendCallback([&] { ++calls; });
    player.Play(std::move(sequence), {.m_loopCount = 3, .m_onComplete = [&] { ++completions; }});
    player.Play(TweenSequence(), {.m_onComplete = [&] { ++completions; }});
    CHECK(player.GetCount() == 2);
    player.Update(0.0);
    CHECK(calls == 3);
    CHECK(completions == 2);
    CHECK(player.GetCount() == 0);
}

TEST_CASE("TweenPlayer: Play, Cancel and Complete from a callback")
{
    TweenPlayer player;
    std::string log;
    float value = 0.0f;
    float other = 0.0f;
    TweenHandle first;
    TweenHandle victim;
    TweenHandle target;

    TweenSequence sequence;
    sequence.Append(1.0, Into(value, 0.0f, 1.0f));
    sequence.InsertCallback(0.5,
                            [&]
                            {
                                log += "a";
                                TweenSequence next;
                                next.AppendCallback([&] { log += "n"; });
                                player.Play(std::move(next));
                                CHECK(player.Cancel(victim));
                                CHECK(player.Complete(target));
                                CHECK(player.Cancel(first));
                                CHECK_FALSE(player.Cancel(first));
                            });
    sequence.InsertCallback(0.5, [&] { log += "never"; });
    first = player.Play(std::move(sequence), {.m_onComplete = [&] { log += "never"; }});

    TweenSequence cancelled;
    cancelled.AppendCallback([&] { log += "never"; });
    TweenSequence completed;
    completed.Append(9.0, Into(other, 0.0f, 9.0f)).AppendCallback([&] { log += "t"; });
    victim = player.Play(std::move(cancelled), {.m_delay = 100.0});
    target = player.Play(std::move(completed), {.m_delay = 100.0, .m_onComplete = [&] { log += "T"; }});

    player.Update(2.0);
    CHECK(log == "atT"); // The new one waits for the next update.
    CHECK(value == 0.5f);
    CHECK(other == 9.0f);
    CHECK(player.GetCount() == 1);
    player.Update(0.0);
    CHECK(log == "atTn");
    CHECK(player.GetCount() == 0);
}

TEST_CASE("TweenPlayer: a sequence completes, pauses or speeds itself up")
{
    TweenPlayer player;
    std::string log;
    TweenHandle handle;
    TweenSequence sequence;
    sequence.AppendCallback(
        [&]
        {
            log += "a";
            CHECK(player.Complete(handle));
        });
    sequence.AppendInterval(5.0).AppendCallback([&] { log += "b"; });
    handle = player.Play(std::move(sequence), {.m_onComplete = [&] { log += "c"; }});
    player.Update(0.1);
    CHECK(log == "abc");

    float value = 0.0f;
    TweenSequence paused;
    paused.Append(10.0, Into(value, 0.0f, 10.0f)).InsertCallback(2.0, [&] { player.SetPaused(handle, true); });
    paused.InsertCallback(4.0, [&] { player.SetSpeed(handle, 2.0); });
    handle = player.Play(std::move(paused));
    player.Update(7.0);
    CHECK(value == 2.0f);
    player.SetPaused(handle, false);
    player.Update(3.0);
    CHECK(value == 6.0f); // Two seconds to reach the second callback, and one at double speed.
    player.CancelAll();

    TweenSequence all;
    all.AppendCallback([&] { player.CancelAll(); }).AppendCallback([&] { log += "never"; });
    player.Play(std::move(all));
    player.Play(TweenSequence(), {.m_onComplete = [&] { log += "never"; }});
    player.Update(1.0);
    CHECK(log == "abc");
    CHECK(player.GetCount() == 0);
}

TEST_CASE("TweenPlayer: expired handles and invalid requests")
{
    TweenPlayer player;
    CHECK_FALSE(player.IsPlaying(TweenHandle{}));
    CHECK_FALSE(player.Cancel(TweenHandle{}));
    const TweenHandle old = player.Play(TweenSequence());
    player.Update(0.0);
    const TweenHandle current = player.Play(TweenSequence(), {.m_delay = 1.0});
    CHECK(current.m_index == old.m_index);
    CHECK_FALSE(current == old);
    CHECK_FALSE(player.IsPlaying(old));
    CHECK_FALSE(player.Cancel(old));
    CHECK_FALSE(player.Complete(old));
    CHECK_FALSE(player.SetPaused(old, true));
    CHECK_FALSE(player.SetSpeed(old, 1.0));
    CHECK(player.IsPlaying(current));

    const ScopedAssertRecorder asserts;
    constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
    CHECK(player.Play(TweenSequence(), {.m_speed = 0.0}) == TweenHandle{});
    CHECK(player.Play(TweenSequence(), {.m_delay = -1.0}) == TweenHandle{});
    CHECK(player.Play(TweenSequence(), {.m_loopCount = TweenPlayback::kInfiniteLoops}) == TweenHandle{});
    CHECK_FALSE(player.SetSpeed(current, kNaN));
    player.Update(-1.0);
    player.Update(kNaN);
    TweenSequence sequence;
    sequence.AppendInterval(-1.0).InsertCallback(kNaN, [] {});
    CHECK(sequence.GetDuration() == 0.0);
    CHECK(player.GetCount() == 1);
#if !REALITY_SHIPPING
    CHECK(asserts.GetCount() == 8);
#endif
}

TEST_CASE("TweenPlayer: Update never allocates")
{
    TweenPlayer player;
    float value = 0.0f;
    int calls = 0;
    for (int i = 0; i < 4; ++i)
    {
        TweenSequence sequence;
        sequence.Append(0.5, Into(value, 0.0f, 1.0f)).Append(0.5, Into(value, 1.0f, 0.0f));
        sequence.InsertCallback(0.25, [&calls] { ++calls; });
        player.Play(std::move(sequence),
                    {.m_loopCount = static_cast<std::uint32_t>(i + 1), .m_loopMode = TweenLoopMode::PingPong});
    }
    const std::size_t before = AllocationCounter::GetCount();
    for (int frame = 0; frame < 600; ++frame)
    {
        player.Update(1.0 / 60.0);
    }
    const std::size_t after = AllocationCounter::GetCount();
    CHECK(after == before);
    CHECK(calls == 10);
    CHECK(player.GetCount() == 0);
}
