#include <RealityEngine/Scene/GameLoop.h>
#include <RealityEngine/Transform/WorldTransformComponent.h>

#include "AllocationCounter.h"
#include "RecordingSystem.h"

#include <doctest/doctest.h>

#include <chrono>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

using namespace reality::engine;
using namespace std::chrono_literals;

namespace
{

class MovingSystem final : public ISystem
{
public:
    explicit MovingSystem(const std::vector<Entity>& targets)
        : m_targets(targets)
    {
    }

    std::string_view GetName() const noexcept override { return "moving"; }

    void Update(World& world, const FrameTime& time) override
    {
        for (const Entity entity : m_targets)
        {
            reality::core::WorldTransform local;
            local.m_position.x = time.elapsed;
            static_cast<void>(world.GetTransforms().SetLocal(entity, local));
        }
    }

private:
    const std::vector<Entity>& m_targets;
};

} // namespace

TEST_CASE("GameLoop locks mobility while running and flushes destructions after each phase")
{
    std::vector<std::string> log;
    Entity doomed = kNullEntity;
    bool aliveInNextPhase = true;
    Entity moved = kNullEntity;
    {
        GameLoop loop;
        World& world = loop.GetWorld();
        doomed = world.Create();
        moved = world.Create();
        REQUIRE(world.GetTransforms().Add(moved) == TransformResult::Success);

        loop.GetSystems().Add(std::make_unique<RecordingSystem>("destroyer", log,
                                                                [&](World& w) { w.DestroyLater(doomed); }),
                              SystemPhase::Update);
        loop.GetSystems().Add(std::make_unique<RecordingSystem>("checker", log,
                                                                [&](World& w) { aliveInNextPhase = w.IsAlive(doomed); }),
                              SystemPhase::PostUpdate);
        // Moves in PreRender, after the first update of the transforms.
        loop.GetSystems().Add(std::make_unique<RecordingSystem>(
                                  "mover", log,
                                  [&](World& w)
                                  {
                                      reality::core::WorldTransform local;
                                      local.m_position.y = 2.0;
                                      static_cast<void>(w.GetTransforms().SetLocal(moved, local));
                                  }),
                              SystemPhase::PreRender);

        CHECK_FALSE(world.GetTransforms().IsMobilityLocked());
        loop.Start();
        CHECK(world.GetTransforms().IsMobilityLocked());
        CHECK(loop.Tick(FrameClock::TimePoint{}).number == 1);
        CHECK_FALSE(aliveInNextPhase);
        CHECK(world.GetRegistry().get<WorldTransformComponent>(moved).Get().m_position.y == 2.0);
        CHECK_FALSE(world.GetTransforms().HasPendingChanges());

        loop.Stop();
        CHECK_FALSE(world.GetTransforms().IsMobilityLocked());
        loop.Start(); // Again; the destructor stops it.
    }
    CHECK(log[log.size() - 4] == "destroyer:stop");
}

TEST_CASE("A frame of GameLoop does not allocate once warmed up")
{
    GameLoop loop;
    World& world = loop.GetWorld();
    std::vector<Entity> roots;
    Entity parent = kNullEntity;
    for (int i = 0; i < 64; ++i)
    {
        const Entity entity = world.Create();
        REQUIRE(world.GetTransforms().Add(entity, {.m_parent = parent}) == TransformResult::Success);
        roots.push_back(entity);
        parent = entity;
    }
    loop.GetSystems().Add(std::make_unique<MovingSystem>(roots), SystemPhase::Update);
    loop.Start();

    FrameClock::TimePoint now{};
    for (int frame = 0; frame < 3; ++frame)
    {
        loop.Tick(now += 16ms);
    }
    const std::size_t before = AllocationCounter::GetCount();
    for (int frame = 0; frame < 10; ++frame)
    {
        loop.Tick(now += 16ms);
    }
    CHECK(AllocationCounter::GetCount() == before);
}
