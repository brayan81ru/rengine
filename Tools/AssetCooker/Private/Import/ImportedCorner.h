#pragma once

namespace reality::cooker
{

// A corner of a triangle, already in mesh space and in the conventions of core::MeshFormat: meters,
// counterclockwise front faces and texture coordinates from the upper left.
struct ImportedCorner
{
    float position[3] = {};
    float normal[3] = {0.0f, 0.0f, 1.0f}; // Unit.
    float tangent[3] = {1.0f, 0.0f, 0.0f}; // Unit. From the source or from MikkTSpace.
    float handedness = 1.0f; // w of a glTF tangent: +1 or -1.
    float texCoord[2] = {};
    float texCoord1[2] = {};
    float color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    bool hasTangent = false; // The source gave it.
};

} // namespace reality::cooker
