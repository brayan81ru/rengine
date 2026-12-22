#include "GpuScene/DrawBatches.h"

#include "../RealityCore/ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <vector>

using namespace reality::renderer;

namespace
{

constexpr MeshPipelineVariant kOpaque{};
constexpr MeshPipelineVariant kMirrored{false, false, true};
constexpr MeshPipelineVariant kMasked{true, false, false};

// Each command is that of its id, and the ranges of VisibleDraw follow one another.
void CheckCommand(const DrawBatches& batches, std::uint32_t id, const DrawBatchKey& key, std::uint32_t firstVisible)
{
    const nvrhi::DrawIndexedIndirectArguments& command = batches.GetCommands()[batches.GetCommandIndices()[id]];
    CHECK(command.startIndexLocation == key.firstIndex);
    CHECK(command.indexCount == key.indexCount);
    CHECK(command.instanceCount == 0);
    CHECK(command.baseVertexLocation == 0);
    CHECK(command.startInstanceLocation == firstVisible);
}

} // namespace

TEST_CASE("DrawBatches: a command for each key, ordered by variant and index, whatever the order of the calls")
{
    const std::vector<DrawBatchKey> keys{{30, 6, kMasked}, {60, 3, kOpaque}, {30, 6, kOpaque}, {0, 9, kMirrored}};
    DrawBatches batches;
    CHECK_FALSE(batches.Update());
    CHECK(batches.GetCommands().empty());
    std::vector<std::uint32_t> ids;
    for (const DrawBatchKey& key : keys)
    {
        ids.push_back(batches.Add(key));
    }
    CHECK(batches.Add(keys[2]) == ids[2]);
    CHECK(batches.Add(keys[2]) == ids[2]);
    REQUIRE(batches.Update());
    CHECK_FALSE(batches.Update());

    CHECK(batches.GetCommands().size() == 4);
    CHECK(batches.GetVisibleCapacity() == 6);
    CheckCommand(batches, ids[2], keys[2], 0);
    CheckCommand(batches, ids[1], keys[1], 3);
    CheckCommand(batches, ids[3], keys[3], 4);
    CheckCommand(batches, ids[0], keys[0], 5);
    for (std::uint32_t variant = 0; variant < MeshPipelineVariant::kCount; ++variant)
    {
        const DrawBatches::Range range = batches.GetVariantRanges()[variant];
        CAPTURE(variant);
        CHECK(range.count == (variant == 0 ? 2u : variant == 1 || variant == 4 ? 1u : 0u));
        CHECK((range.count == 0 || range.first == (variant == 0 ? 0u : variant == 1 ? 2u : 3u)));
    }
}

TEST_CASE("DrawBatches: the ids stay while they are in use")
{
    DrawBatches batches;
    const DrawBatchKey late{100, 3, kOpaque};
    const DrawBatchKey early{0, 3, kOpaque};
    const std::uint32_t lateId = batches.Add(late);
    REQUIRE(batches.Update());
    CHECK(batches.GetCommandIndices()[lateId] == 0);
    const std::uint32_t earlyId = batches.Add(early);
    CHECK(batches.Add(early) == earlyId);
    REQUIRE(batches.Update());
    CheckCommand(batches, lateId, late, 2);
    CheckCommand(batches, earlyId, early, 0);

    batches.Remove(earlyId);
    REQUIRE(batches.Update());
    CHECK(batches.GetCommands().size() == 2);
    CheckCommand(batches, lateId, late, 1);
    batches.Remove(earlyId);
    REQUIRE(batches.Update());
    CHECK(batches.GetCommands().size() == 1);
    CheckCommand(batches, lateId, late, 0);
    CHECK(batches.Add({50, 3, kMasked}) == earlyId); // It was free.
    REQUIRE(batches.Update());
    CHECK(batches.GetVariantRanges()[kMasked.ToIndex()].first == 1);

    batches.Remove(lateId);
    const ScopedAssertRecorder asserts;
    batches.Remove(lateId);
    batches.Remove(1000);
    CHECK(asserts.GetCount() == 2);
    batches.Remove(earlyId);
    REQUIRE(batches.Update());
    CHECK(batches.GetCommands().empty());
    CHECK(batches.GetVisibleCapacity() == 0);
}

TEST_CASE("DrawBatches: 10000 instances have the commands of 10")
{
    const auto count = [](std::uint32_t instances) {
        DrawBatches batches;
        for (std::uint32_t i = 0; i < instances; ++i)
        {
            batches.Add({(i % 5) * 30, 30, i % 2 == 0 ? kOpaque : kMasked});
        }
        batches.Update();
        CHECK(batches.GetVisibleCapacity() == instances);
        return batches.GetCommands().size();
    };
    CHECK(count(10) == 10);
    CHECK(count(10000) == 10);
}
