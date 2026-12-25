#pragma once

namespace reality::engine
{
class ConsoleCommands;
class MaterialParameters;
}

namespace reality::sandbox
{

// The materials of the scene that change while it runs: the color and the light of Materials/PaintGlow.rmat go up
// and down; by day only the color is seen. Those of Projects/Sandbox/Assets/Materials are made only of text files.
//
// CVars, read by every Update:
// - sys.Sandbox.Materials.PulseSpeed: cycles per second, 0 stops it. Defaults to 0.5.
// - sys.Sandbox.Materials.PulseLuminance: the highest one, cd/m2. Defaults to 40.
//
// Lifetime: the MaterialParameters must outlive it. Threads: the Game Thread.
class SandboxMaterials
{
public:
    explicit SandboxMaterials(engine::MaterialParameters& parameters) noexcept;

    // "material.set" and "material.reset". This object must outlive the calls.
    void RegisterCommands(engine::ConsoleCommands& commands);

    // Once per frame.
    void Update(float seconds);

private:
    engine::MaterialParameters& m_parameters;
    double m_phase = 0.0; // Cycles, in [0, 1).
};

} // namespace reality::sandbox
