#pragma once

#include <RealityCore/DebugDraw/DebugLine.h>
#include <RealityCore/DebugDraw/DebugTriangle.h>

#include <span>

namespace reality::core
{

// Where any module draws lines and triangles to see what it does, without knowing the renderer: physics, navigation,
// gizmos. DebugShapes makes everything else with them. DebugDrawQueue is the implementation of the engine.
//
// Coordinates that are not finite are ignored.
//
// Ownership: whoever draws receives a reference and does not keep it longer than its owner says.
// Threads: those of the implementation. DebugDrawQueue belongs to one thread.
class IDebugDraw
{
public:
    virtual ~IDebugDraw() = default;

    virtual void AddLines(std::span<const DebugLine> lines) = 0;
    virtual void AddTriangles(std::span<const DebugTriangle> triangles) = 0;

protected:
    IDebugDraw() = default;
    IDebugDraw(const IDebugDraw&) = default;
    IDebugDraw& operator=(const IDebugDraw&) = default;
};

} // namespace reality::core
