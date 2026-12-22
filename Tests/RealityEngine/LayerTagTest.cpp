#include <RealityEngine/Scene/World.h>
#include <RealityEngine/Transform/LayerRegistry.h>
#include <RealityEngine/Transform/TagComponent.h>
#include <RealityEngine/Transform/TransformComponent.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <ostream>
#include <string_view>

using namespace reality::engine;

TEST_CASE("LayerMask with layers 0, 31 and 32")
{
    static_assert(LayerMask::Of(0).m_bits == 1u);
    static_assert(LayerMask::Of(31).m_bits == 0x8000'0000u);
    static_assert(LayerMask::Of(32).m_bits == 0u);
    CHECK(LayerMask::All().Contains(0));
    CHECK(LayerMask::All().Contains(31));
    CHECK_FALSE(LayerMask::All().Contains(32));
    const LayerMask mask = LayerMask::Of(0) | LayerMask::Of(31);
    CHECK((mask & LayerMask::Of(31)) == LayerMask::Of(31));
    CHECK_FALSE((~mask).Contains(0));
    CHECK((~mask).Contains(1));

    World world;
    const Entity entity = world.Create();
    REQUIRE(world.GetTransforms().Add(entity, {.m_layer = 31}) == TransformResult::Success);
    TransformComponent& transform = world.GetRegistry().get<TransformComponent>(entity);
    CHECK(transform.GetLayer() == 31);
    ScopedAssertRecorder recorder;
    transform.SetLayer(32);
    CHECK(transform.GetLayer() == 31);
#if !REALITY_SHIPPING
    CHECK(recorder.GetCount() == 1);
#endif
    transform.SetLayer(0);
    CHECK(transform.GetLayer() == 0);
}

TEST_CASE("LayerRegistry names")
{
    LayerRegistry layers;
    CHECK(layers.GetName(0) == "Default");
    CHECK(layers.SetName(31, "Water"));
    CHECK(layers.SetName(31, "Water"));
    CHECK_FALSE(layers.SetName(1, "Water"));
    CHECK_FALSE(layers.SetName(32, "Other"));
    CHECK(layers.GetName(32).empty());
    CHECK(layers.Find("Water") == 31);
    CHECK_FALSE(layers.Find("water").has_value());
    CHECK_FALSE(layers.Find("").has_value());
    const std::array<std::string_view, 3> names{"Default", "Water", "Missing"};
    CHECK(layers.GetMask(names) == (LayerMask::Of(0) | LayerMask::Of(31)));
    CHECK(layers.SetName(31, ""));
    CHECK(layers.SetName(1, "Water"));
}

TEST_CASE("Tags are a sorted set")
{
    static_assert(Tag::FromName("Player") != Tag::FromName("player"));
    TagComponent tags;
    CHECK(tags.Add(Tag{3}));
    CHECK(tags.Add(Tag{1}));
    CHECK(tags.Add(Tag{2}));
    CHECK_FALSE(tags.Add(Tag{2}));
    CHECK(tags.GetTags().size() == 3);
    CHECK(std::ranges::is_sorted(tags.GetTags()));
    CHECK(tags.Has(Tag{1}));
    CHECK(tags.Remove(Tag{1}));
    CHECK_FALSE(tags.Remove(Tag{1}));
    CHECK_FALSE(tags.Has(Tag{1}));
}
