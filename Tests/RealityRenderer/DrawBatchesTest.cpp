#include "GpuScene/DrawBatches.h"

#include "../RealityCore/ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <vector>

using namespace reality::renderer;

namespace
{

constexpr MaterialProgramId kFirst{0};
constexpr MaterialProgramId kSecond{1};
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

TEST_CASE("DrawBatches: a command for each key, ordered by pipeline and index, whatever the order of the calls")
{
    const std::vector<DrawBatchKey> keys{
        {30, 6, kFirst, kMasked}, {60, 3, kFirst, kOpaque}, {30, 6, kFirst, kOpaque}, {0, 9, kFirst, kMirrored}};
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
    REQUIRE(batches.GetBucketRanges().size() == 5); // Up to the masked one.
    for (std::uint32_t bucket = 0; bucket < 5; ++bucket)
    {
        const DrawBatches::Range range = batches.GetBucketRanges()[bucket];
        CAPTURE(bucket);
        CHECK(range.count == (bucket == 0 ? 2u : bucket == 1 || bucket == 4 ? 1u : 0u));
        CHECK((range.count == 0 || range.first == (bucket == 0 ? 0u : bucket == 1 ? 2u : 3u)));
    }
}

TEST_CASE("DrawBatches: the same mesh with another material shader is another command, after all those of the first")
{
    DrawBatches batches;
    const DrawBatchKey second{0, 3, kSecond, kOpaque};
    const DrawBatchKey first{0, 3, kFirst, kMasked};
    CHECK(second.GetBucket() == MeshPipelineVariant::kCount);
    const std::uint32_t secondId = batches.Add(second);
    const std::uint32_t firstId = batches.Add(first);
    CHECK(firstId != secondId);
    REQUIRE(batches.Update());
    CheckCommand(batches, firstId, first, 0);
    CheckCommand(batches, secondId, second, 1);
    REQUIRE(batches.GetBucketRanges().size() == MeshPipelineVariant::kCount + 1);
    CHECK(batches.GetBucketRanges()[MeshPipelineVariant::kCount].first == 1);
    CHECK(batches.GetBucketRanges()[MeshPipelineVariant::kCount].count == 1);
    batches.Remove(secondId);
    REQUIRE(batches.Update());
    CHECK(batches.GetBucketRanges().size() == kMasked.ToIndex() + 1);
}

TEST_CASE("DrawBatches: the ids stay while they are in use")
{
    DrawBatches batches;
    const DrawBatchKey late{100, 3, kFirst, kOpaque};
    const DrawBatchKey early{0, 3, kFirst, kOpaque};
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
    CHECK(batches.Add({50, 3, kFirst, kMasked}) == earlyId); // It was free.
    REQUIRE(batches.Update());
    CHECK(batches.GetBucketRanges()[kMasked.ToIndex()].first == 1);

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
            batches.Add({(i % 5) * 30, 30, kFirst, i % 2 == 0 ? kOpaque : kMasked});
        }
        batches.Update();
        CHECK(batches.GetVisibleCapacity() == instances);
        return batches.GetCommands().size();
    };
    CHECK(count(10) == 10);
    CHECK(count(10000) == 10);
}
