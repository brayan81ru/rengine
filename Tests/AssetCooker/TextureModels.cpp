#include "TextureModels.h"

#include "GlbBuilder.h"

std::vector<std::byte> TextureModels::Glb(std::string_view images, int textureCount, std::string_view material,
                                          const std::vector<std::byte>& embedded)
{
    GlbBuilder glb;
    const int positions = glb.AddFloats({0, 0, 0, 1, 0, 0, 0, 1, 0}, 3);
    const int texCoords = glb.AddFloats({0, 1, 1, 1, 0, 0}, 2);
    const int indices = glb.AddIndices({0, 1, 2});
    if (!embedded.empty())
    {
        glb.AddBytes(embedded);
    }
    std::string textures;
    for (int i = 0; i < textureCount; ++i)
    {
        textures += (i == 0 ? "" : ",") + std::string("{\"source\":") + std::to_string(i) + ",\"sampler\":0}";
    }
    std::string body = "\"images\":" + std::string(images) + ",\"textures\":[" + textures +
                       "],\"samplers\":[{\"magFilter\":9728,\"wrapS\":33071,\"wrapT\":33648}],"
                       "\"materials\":[{\"name\":\"Painted\"," +
                       std::string(material) + "}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":" +
                       std::to_string(positions) + ",\"TEXCOORD_0\":" + std::to_string(texCoords) +
                       "},\"indices\":" + std::to_string(indices) +
                       ",\"material\":0}]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"scene\":0";
    return glb.Build(body);
}
