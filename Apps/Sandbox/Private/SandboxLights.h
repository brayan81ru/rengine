#pragma once

#include <vector>

namespace reality::renderer
{
struct PunctualLightProxy;
}

namespace reality::sandbox
{

// Colored point and spot lights that move in circles over the floor, one of every four a spot from above. They go
// directly to the proxy: their components are of the Ticket 9.1.
//
// CVars, read by every call:
// - sys.Sandbox.Lights.Count: from 0 to 1024. Defaults to 256.
// - sys.Sandbox.Lights.Intensity: candela of a point light; a spot has eight times more. Defaults to 16.
// - sys.Sandbox.Lights.Range: meters of a point light; a spot reaches three times farther. Defaults to 2.
// - sys.Sandbox.Lights.Speed: of the movement, 0 stops it. Defaults to 1.
//
// Threads: the Game Thread.
class SandboxLights
{
public:
    // Once per frame.
    void Update(float seconds);

    // Adds the lights.
    void CopyTo(std::vector<renderer::PunctualLightProxy>& lights) const;

private:
    double m_time = 0.0; // Seconds of movement.
};

} // namespace reality::sandbox
