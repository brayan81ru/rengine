#pragma once

#include <RealityCore/Math/Glm.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

class AssetImage;

// A LOD of one submesh, to make the .rmesh of a mesh with it, or with several ones.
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
    // One file with several LODs, each one with its error in meters. All with the same optional streams.
    static std::vector<std::byte> Build(std::span<const MeshSource> lods, std::span<const float> errors);

    // One LOD with a submesh for each part, each one with its material slot. Without optional streams.
    static std::vector<std::byte> BuildSubmeshes(std::span<const MeshSource> parts);

    // From -1 to 1 in X and Y, facing +Z, with +Y of the texture upwards.
    static MeshSource Quad();
    // From -1 to 1 in each axis, facing outwards.
    static MeshSource Box();
    // A wavy surface of size x size quads from -1 to 1 in X and Y, facing +Z.
    static MeshSource Waves(std::uint32_t size);
    // Of radius 1, with twice as many columns as rows. Its normals are exact, also when they are interpolated.
    static MeshSource Sphere(std::uint32_t rows);

private:
    void SetStreams(AssetImage& image, std::uint32_t lod) const;
};
