// What a PersistentBuffer sends, without executing the graph: the GPU tests read the results.
#include "FakeRendererContext.h"
#include "GpuScene/PersistentBuffer.h"

#include <RealityRenderCore/RDG/RenderGraph.h>

#include <doctest/doctest.h>

#include <array>
#include <memory>
#include <span>
#include <vector>

using namespace reality;
using renderer::PersistentBuffer;

namespace
{

void Write(PersistentBuffer& buffer, std::uint32_t first, const std::vector<std::uint32_t>& values)
{
    buffer.Write(first, std::as_bytes(std::span(values)));
}

} // namespace

TEST_CASE("PersistentBuffer: what is between is zero, and also sent")
{
    FakeRendererContext context;
    const auto buffer = PersistentBuffer::Create(context.Get(), "Buffer", 4, 16);
    REQUIRE(buffer);
    rendercore::RenderGraph graph;
    CHECK(buffer->AddUploadPass(graph) != rendercore::RdgBufferId::Invalid);
    CHECK(graph.GetPasses().empty());
    CHECK(buffer->GetUploadedBytes() == 0);

    Write(*buffer, 5, {7, 0});
    CHECK(buffer->GetData().size() == 7 * 4);
    graph.Reset();
    CHECK(buffer->AddUploadPass(graph) != rendercore::RdgBufferId::Invalid);
    CHECK(graph.GetPasses().size() == 1);
    CHECK(buffer->GetUploadedBytes() == 7 * 4);

    // That graph was not executed, so the GPU still needs them.
    graph.Reset();
    static_cast<void>(buffer->AddUploadPass(graph));
    CHECK(buffer->GetUploadedBytes() == 7 * 4);
}

TEST_CASE("PersistentBuffer: when it grows, all of it is sent to the new buffer")
{
    FakeRendererContext context;
    const auto buffer = PersistentBuffer::Create(context.Get(), "Buffer", 4, 4);
    REQUIRE(buffer);
    Write(*buffer, 0, {1, 2, 3});
    rendercore::RenderGraph graph;
    static_cast<void>(buffer->AddUploadPass(graph));
    const nvrhi::BufferHandle previous = buffer->Get();
    Write(*buffer, 8, {9});
    graph.Reset();
    static_cast<void>(buffer->AddUploadPass(graph));
    CHECK(buffer->Get() != previous.Get());
    CHECK(buffer->Get()->getDesc().byteSize == 16 * 4);
    CHECK(buffer->GetUploadedBytes() == 9 * 4);
}
