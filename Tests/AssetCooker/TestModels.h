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
};
