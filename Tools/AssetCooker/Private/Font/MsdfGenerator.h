#pragma once

#include <Cook/FontSettings.h>
#include <Font/GlyphBitmap.h>
#include <Font/ImportedGlyph.h>

namespace reality::cooker
{

// Multi-channel signed distance fields with the core of msdfgen (MIT), without its extensions, so without FreeType nor
// Skia. Overlapping contours are solved by msdfgen, and its error correction is on.
//
// The only file that includes msdfgen is its .cpp.
//
// Threads: stateless; safe from the workers.
class MsdfGenerator
{
public:
    // The outline is centered in whole texels. Its orientation does not matter: it is corrected.
    static GlyphBitmap Generate(const ImportedGlyph& glyph, const FontSettings& settings);
};

} // namespace reality::cooker
