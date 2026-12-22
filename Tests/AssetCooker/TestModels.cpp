#include "TestModels.h"

#include "GlbBuilder.h"

#include <cstdint>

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
