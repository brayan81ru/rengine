#pragma once

#include <Import/ImportedCorner.h>
#include <Mesh/MeshVertex.h>

#include <cstdint>

namespace reality::cooker
{

class VertexEncoder
{
public:
    // Octahedral mapping of a unit vector, as docs/formats/rmesh.md: e, both in [-1, 1].
    // Source: Cigolle et al., "A Survey of Efficient Representations for Independent Unit Vectors",
    // JCGT 3(2), 2014.
    static void EncodeOctahedral(const float (&vector)[3], double (&e)[2]) noexcept;

    static MeshVertex Encode(const ImportedCorner& corner) noexcept;
};

} // namespace reality::cooker
