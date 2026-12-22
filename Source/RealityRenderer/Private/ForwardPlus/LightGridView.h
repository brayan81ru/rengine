#pragma once

#include <RealityRenderCore/RDG/RdgBufferId.h>

#include <nvrhi/nvrhi.h>

namespace reality::renderer
{

// The grid of lights in the graph of a frame, for whoever shades with it. See LightGrid. Without lights it is valid too,
// with a count of zero: a shader needs no other version.
struct LightGridView
{
    nvrhi::IBuffer* constants = nullptr; // Volatile, LightGridConstants. Not in the graph.
    rendercore::RdgBufferId lights = rendercore::RdgBufferId::Invalid; // PunctualLightData.
    // std::uint32_t: the bit i % 32 of the word cell * wordsPerCell + i / 32 is the light i. The cells go by x, y and z.
    rendercore::RdgBufferId cells = rendercore::RdgBufferId::Invalid;

    bool IsValid() const noexcept
    {
        return constants != nullptr && lights != rendercore::RdgBufferId::Invalid
            && cells != rendercore::RdgBufferId::Invalid;
    }
};

} // namespace reality::renderer
