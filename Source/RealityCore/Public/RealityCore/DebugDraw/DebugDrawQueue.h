#pragma once

#include <RealityCore/DebugDraw/DebugDrawData.h>
#include <RealityCore/DebugDraw/IDebugDraw.h>

namespace reality::core
{

// Keeps what is drawn until it is copied for the renderer, and as long as DebugStyle::m_duration says:
//
//   queue.Advance(seconds);               // Start of the frame: removes what is over.
//   ... the systems draw ...
//   extractor.Extract(..., proxy);        // It clears the proxy.
//   queue.CopyTo(proxy.debugDraw);
//
// CVar r.DebugDraw.MaxPrimitives: lines plus triangles that it holds. The rest is dropped, and logged as a warning
// once. Defaults to 262144, at least 0.
//
// Ownership: the application, one for each thread that draws. After the first frames it allocates nothing.
// Threads: only one. Another thread uses its own queue, and its owner copies it while that thread waits in a barrier.
class DebugDrawQueue final : public IDebugDraw
{
public:
    DebugDrawQueue() = default;

    DebugDrawQueue(const DebugDrawQueue&) = delete;
    DebugDrawQueue& operator=(const DebugDrawQueue&) = delete;

    void AddLines(std::span<const DebugLine> lines) override;
    void AddTriangles(std::span<const DebugTriangle> triangles) override;

    // Subtracts the time from what each one has left, and then removes those with nothing left. So one without
    // duration is seen in exactly one frame, and the others in one at least. seconds: not negative (asserted).
    void Advance(float seconds);

    // Adds everything at the end of data, in the order in which it was drawn.
    void CopyTo(DebugDrawData& data) const;

    void Clear() noexcept { m_data.Clear(); }

private:
    DebugDrawData m_data; // Here m_duration is the time that is left.
    bool m_isOverflowLogged = false;
};

} // namespace reality::core
