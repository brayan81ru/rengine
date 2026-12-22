#pragma once

#include <Texture/MipImage.h>

namespace reality::cooker
{

// Box filter weighted by the exact area that each source texel covers, so that sizes that are not a
// power of two do not lose or shift texels.
class MipFilter
{
public:
    // Half the size, rounded down and at least 1. With alphaWeighted, the color of each texel counts
    // as much as its alpha.
    static MipImage Halve(const MipImage& source, bool alphaWeighted);

    // Makes the RGB of every texel a unit vector; one without direction becomes +Z.
    static void Renormalize(MipImage& normals);
};

} // namespace reality::cooker
