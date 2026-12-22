#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// Models with textures that the tests generate.
class TextureModels
{
public:
    // A triangle with texture coordinates and one material, "Painted". images: the "images" array;
    // material: the members of the material. A texture i shows the image i. embedded goes into the
    // buffer view 3, after those of the geometry.
    static std::vector<std::byte> Glb(std::string_view images, int textureCount, std::string_view material,
                                      const std::vector<std::byte>& embedded = {});
};
