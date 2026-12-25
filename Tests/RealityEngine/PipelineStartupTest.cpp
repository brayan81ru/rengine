#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityEngine/Application/PipelineStartup.h>
#include <RealityEngine/Application/StartupPhase.h>
#include <RealityRenderCore/Shaders/PipelineProgress.h>

#include <doctest/doctest.h>

using namespace reality;
using engine::PipelineStartup;
using engine::StartupPhase;
using rendercore::PipelineUrgency;

namespace
{

rendercore::PipelineProgress::Group& GroupOf(rendercore::PipelineProgress& progress, PipelineUrgency urgency)
{
    return progress.groups[static_cast<std::size_t>(urgency)];
}

} // namespace

TEST_CASE("PipelineStartup: waits for what its mode says, and shows the screen only if it takes long")
{
    rendercore::PipelineProgress progress;
    GroupOf(progress, PipelineUrgency::Required) = {.requested = 2, .finished = 1};
    GroupOf(progress, PipelineUrgency::InUse) = {.requested = 1, .finished = 0};
    GroupOf(progress, PipelineUrgency::Predicted) = {.requested = 1, .finished = 0};

    PipelineStartup precompile(true);
    PipelineStartup background(false);
    CHECK(precompile.Update(progress, 0.0) == StartupPhase::Required);
    CHECK_FALSE(precompile.IsScreenVisible());
    CHECK(precompile.GetFraction() == doctest::Approx(0.25f));
    CHECK(precompile.Update(progress, 10.0) == StartupPhase::Required);
    CHECK(precompile.IsScreenVisible());

    GroupOf(progress, PipelineUrgency::Required).finished = 2;
    GroupOf(progress, PipelineUrgency::Predicted).finished = 1;
    CHECK(background.Update(progress, 10.0) == StartupPhase::Done);
    CHECK_FALSE(background.IsScreenVisible());
    // Those in use too, and the bar does not go back when more are asked for.
    CHECK(precompile.Update(progress, 10.0) == StartupPhase::Predicted);
    CHECK(precompile.GetFraction() == doctest::Approx(0.75f));
    GroupOf(progress, PipelineUrgency::Predicted).requested = 9;
    CHECK(precompile.Update(progress, 10.0) == StartupPhase::Predicted);
    CHECK(precompile.GetFraction() == doctest::Approx(0.75f));

    GroupOf(progress, PipelineUrgency::InUse).finished = 1;
    GroupOf(progress, PipelineUrgency::Predicted).finished = 9;
    CHECK(precompile.Update(progress, 10.0) == StartupPhase::Done);
    CHECK_FALSE(precompile.IsScreenVisible());
    CHECK(precompile.GetFraction() == 1.0f);
}
