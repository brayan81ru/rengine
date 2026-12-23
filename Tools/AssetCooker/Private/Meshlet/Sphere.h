#pragma once

namespace reality::cooker
{

// A bounding sphere in mesh space and meters.
struct Sphere
{
    float center[3] = {};
    float radius = 0.0f;
};

} // namespace reality::cooker
