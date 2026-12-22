#pragma once

#include <RealityCore/Formats/DxgiFormat.h>

#include <nvrhi/nvrhi.h>

namespace reality::renderer
{

// The format of NVRHI for each one that a .dds may have. A pure function, safe from any thread.
class TextureFormat
{
public:
    TextureFormat() = delete;

    // UNKNOWN if there is none.
    static nvrhi::Format FromDxgi(core::DxgiFormat format) noexcept;
};

} // namespace reality::renderer
