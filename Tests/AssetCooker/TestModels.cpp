#include "TestModels.h"

#include "GlbBuilder.h"

#include <cmath>
#include <cstdint>
#include <string>

namespace
{

// Six faces of side x side squares, counterclockwise seen from outside.
std::vector<std::byte> CubeFaces(int side, bool round)
{
    GlbBuilder glb;
    std::string primitives;
    for (int face = 0; face < 6; ++face)
    {
        const int axis = face / 2;
        const int sign = face % 2 == 0 ? 1 : -1;
        std::vector<float> positions;
        std::vector<float> normals;
        std::vector<float> texCoords;
        for (int v = 0; v <= side; ++v)
        {
            for (int u = 0; u <= side; ++u)
            {
                // Integers, the same on both sides of an edge of the cube.
                int cell[3] = {};
                cell[axis] = sign * side;
                cell[(axis + 1) % 3] = 2 * u - side;
                cell[(axis + 2) % 3] = 2 * v - side;
                float position[3];
                float normal[3] = {};
                normal[axis] = static_cast<float>(sign);
                if (round)
                {
                    const int bump = (cell[0] * cell[0] + 3 * cell[1] * cell[1] + 5 * cell[2] * cell[2]) % 7;
                    const float length = std::sqrt(static_cast<float>(cell[0] * cell[0] + cell[1] * cell[1] +
                                                                      cell[2] * cell[2]));
                    for (int i = 0; i < 3; ++i)
                    {
                        normal[i] = static_cast<float>(cell[i]) / length;
                        position[i] = normal[i] * (1.0f + static_cast<float>(bump) / 512.0f);
                    }
                }
                else
                {
                    for (int i = 0; i < 3; ++i)
                    {
                        position[i] = static_cast<float>(cell[i]) / static_cast<float>(side);
                    }
                }
                positions.insert(positions.end(), position, position + 3);
                normals.insert(normals.end(), normal, normal + 3);
                texCoords.insert(texCoords.end(), {static_cast<float>(u) / static_cast<float>(side),
                                                   static_cast<float>(v) / static_cast<float>(side)});
            }
        }
        std::vector<std::uint16_t> indices;
        for (int v = 0; v < side; ++v)
        {
            for (int u = 0; u < side; ++u)
            {
                const auto a = static_cast<std::uint16_t>(v * (side + 1) + u);
                const auto b = static_cast<std::uint16_t>(a + 1);
                const auto c = static_cast<std::uint16_t>(a + side + 1);
                const auto d = static_cast<std::uint16_t>(c + 1);
                if (sign > 0)
                {
                    indices.insert(indices.end(), {a, b, d, a, d, c});
                }
                else
                {
                    indices.insert(indices.end(), {a, d, b, a, c, d});
                }
            }
        }
        const int position = glb.AddFloats(positions, 3);
        const int normal = glb.AddFloats(normals, 3);
        const int texCoord = glb.AddFloats(texCoords, 2);
        primitives += std::string(face == 0 ? "" : ",") + "{\"attributes\":{\"POSITION\":" + std::to_string(position) +
                      ",\"NORMAL\":" + std::to_string(normal) + ",\"TEXCOORD_0\":" + std::to_string(texCoord) +
                      "},\"indices\":" + std::to_string(glb.AddIndices(indices)) +
                      ",\"material\":" + std::to_string(face / 3) + "}";
    }
    return glb.Build("\"materials\":[{\"name\":\"One\"},{\"name\":\"Two\"}],\"meshes\":[{\"primitives\":[" +
                     primitives + "]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0");
}

} // namespace

std::vector<std::byte> TestModels::Sphere(int side)
{
    return CubeFaces(side, true);
}

std::vector<std::byte> TestModels::Cube(int side)
{
    return CubeFaces(side, false);
}

std::vector<std::byte> TestModels::Quad(std::string_view nodeMembers, bool withTangents)
{
    GlbBuilder glb;
    const int positions = glb.AddFloats({0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0}, 3);
    const int normals = glb.AddFloats({0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}, 3);
    const int texCoords = glb.AddFloats({0.25f, 0.75f, 0.75f, 0.75f, 0.75f, 0.25f, 0.25f, 0.25f}, 2);
    std::string attributes = "\"POSITION\":" + std::to_string(positions) + ",\"NORMAL\":" + std::to_string(normals) +
                             ",\"TEXCOORD_0\":" + std::to_string(texCoords);
    if (withTangents)
    {
        attributes += ",\"TANGENT\":" + std::to_string(glb.AddFloats({1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1}, 4));
    }
    const int indices = glb.AddIndices({0, 1, 2, 0, 2, 3});
    std::string node = "\"mesh\":0";
    if (!nodeMembers.empty())
    {
        node += ",";
        node += nodeMembers;
    }
    return glb.Build("\"meshes\":[{\"primitives\":[{\"attributes\":{" + attributes +
                     "},\"indices\":" + std::to_string(indices) + "}]}],\"nodes\":[{" + node +
                     "}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0");
}

std::vector<std::byte> TestModels::Grid()
{
    constexpr int kSide = 32;
    std::vector<float> positions;
    std::vector<float> texCoords;
    std::vector<float> normals;
    for (int y = 0; y <= kSide; ++y)
    {
        for (int x = 0; x <= kSide; ++x)
        {
            // Heights in sixty-fourths: exact in binary.
            const int height = (x * x + 3 * y * y + x * y) % 11;
            positions.insert(positions.end(), {static_cast<float>(x) / 8.0f, static_cast<float>(height) / 64.0f,
                                               static_cast<float>(y) / 8.0f});
            normals.insert(normals.end(), {0.0f, 1.0f, 0.0f});
            texCoords.insert(texCoords.end(), {static_cast<float>(x) / 32.0f, static_cast<float>(y) / 32.0f});
        }
    }
    std::vector<std::uint16_t> halves[2];
    for (int y = 0; y < kSide; ++y)
    {
        for (int x = 0; x < kSide; ++x)
        {
            const auto a = static_cast<std::uint16_t>(y * (kSide + 1) + x);
            const auto b = static_cast<std::uint16_t>(a + kSide + 1);
            auto& half = halves[x < kSide / 2 ? 0 : 1];
            half.insert(half.end(), {a, b, static_cast<std::uint16_t>(a + 1), static_cast<std::uint16_t>(a + 1), b,
                                     static_cast<std::uint16_t>(b + 1)});
        }
    }
    GlbBuilder glb;
    const std::string attributes =
        "\"attributes\":{\"POSITION\":" + std::to_string(glb.AddFloats(positions, 3)) +
        ",\"NORMAL\":" + std::to_string(glb.AddFloats(normals, 3)) +
        ",\"TEXCOORD_0\":" + std::to_string(glb.AddFloats(texCoords, 2)) + "}";
    const std::string first = std::to_string(glb.AddIndices(halves[0]));
    const std::string second = std::to_string(glb.AddIndices(halves[1]));
    return glb.Build(
        "\"materials\":[{\"name\":\"Stone\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.5,0.25,0.125,1],"
        "\"metallicFactor\":0,\"roughnessFactor\":0.75},\"emissiveFactor\":[0.5,0.5,0.5],"
        "\"extensions\":{\"KHR_materials_emissive_strength\":{\"emissiveStrength\":4}}},"
        "{\"name\":\"Mo/ss\",\"alphaMode\":\"MASK\",\"alphaCutoff\":0.25,\"doubleSided\":true}],"
        "\"extensionsUsed\":[\"KHR_materials_emissive_strength\"],"
        "\"meshes\":[{\"primitives\":[{" + attributes + ",\"indices\":" + first + ",\"material\":0},{" + attributes +
        ",\"indices\":" + second + ",\"material\":1}]}],"
        "\"nodes\":[{\"children\":[1],\"translation\":[1,2,3]},"
        "{\"mesh\":0,\"rotation\":[0,0.38268343,0,0.92387953],\"scale\":[1.5,2,0.75]}],"
        "\"scenes\":[{\"nodes\":[0]}],\"scene\":0");
}
