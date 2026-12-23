#pragma once

#include <Material/SourceMaterial.h>

#include <string>

namespace reality::cooker
{

// The JSON of a .rmaterial, which MaterialSourceReader reads back with the same values.
class MaterialSourceWriter
{
public:
    // master: not an instance. Only the values that differ from those of the format are written for the sampling of a
    // texture and for the blend mode.
    static std::string Write(const SourceMaterial& master);
};

} // namespace reality::cooker
