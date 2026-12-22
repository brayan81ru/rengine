#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstddef>
#include <cstdint>
#include <vector>

// A mesh of one LOD and one submesh, to make its .rmesh.
struct MeshSource
{
    struct Vertex
    {
        glm::vec3 position{0.0f};
        glm::vec3 normal{0.0f, 0.0f, 1.0f};
        glm::vec4 tangent{1.0f, 0.0f, 0.0f, 1.0f}; // w: the handedness.
        glm::vec2 texCoord{0.0f}; // (0, 0) is the top left corner of the texture.
    };

    std::vector<Vertex> vertices;
    std::vector<glm::vec2> texCoords1; // Empty, or one for each vertex.
    std::vector<glm::u8vec4> colors; // Empty, or one for each vertex.
    std::vector<std::uint32_t> indices;

    std::vector<std::byte> Build() const;

    // From -1 to 1 in X and Y, facing +Z, with +Y of the texture upwards.
    static MeshSource Quad();
    // A wavy surface of size x size quads from -1 to 1 in X and Y, facing +Z.
    static MeshSource Waves(std::uint32_t size);
    // Of radius 1, with twice as many columns as rows. Its normals are exact, also when they are interpolated.
    static MeshSource Sphere(std::uint32_t rows);
};
