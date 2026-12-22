#pragma once

#include <RealityCore/Formats/MeshVertexAttributes.h>
#include <RealityCore/Formats/MeshVertexColor.h>
#include <RealityCore/Formats/MeshVertexPosition.h>
#include <RealityCore/Formats/MeshVertexTexCoord.h>

namespace reality::cooker
{

// The streams of one vertex, as they are stored. Vertices with the same bytes are welded.
struct MeshVertex
{
    core::MeshVertexPosition position;
    core::MeshVertexAttributes attributes;
    core::MeshVertexTexCoord texCoord1;
    core::MeshVertexColor color;
};
static_assert(sizeof(MeshVertex) == 40); // No padding, which welding would compare.

} // namespace reality::cooker
