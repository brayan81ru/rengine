#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// Models that the tests generate. Only exact arithmetic, so their bytes are equal everywhere.
class TestModels
{
public:
    // Unit quad facing +Z with u to +X and v (from the top) to -Y, in a node with the given members
    // such as "\"scale\":[-1,1,1]". With tangents, the file gives (1, 0, 0, 1).
    static std::vector<std::byte> Quad(std::string_view nodeMembers = {}, bool withTangents = false);

    // Bumpy 32 x 32 grid of two materials, one per half, in a rotated and scaled child node.
    static std::vector<std::byte> Grid();

    // Closed bumpy sphere of 6 x side x side x 2 triangles, made from a cube: the UVs of each face are their own, so the
    // edges of the cube are seams, and the two halves of the faces have a material each.
    static std::vector<std::byte> Sphere(int side = 40);

    // Closed flat cube of 6 x side x side x 2 triangles with the normals of its faces: every edge of the cube is a
    // hard edge.
    static std::vector<std::byte> Cube(int side = 24);
};
