#pragma once

#include <RealityCore/Material/MaterialTextureUsage.h>
#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/NodeId.h>

#include <cstddef>
#include <string>
#include <string_view>

namespace reality::assetmeta
{

struct MaterialGraphSource;

// The changes of a material graph that touch both its nodes and its lists of parameters and textures, which name each other.
// A function that returns false or an empty name changes nothing.
//
// Stateless. Threads: that of the source.
class MaterialGraphEdits
{
public:
    MaterialGraphEdits() = delete;

    // The starting point of a new asset: the output node of the base, Core_PBR as the default, and a color parameter.
    static void MakeDefault(MaterialGraphSource& source, std::string_view shaderBase);

    // A valid name, an HLSL identifier, that neither list has: "Base Color" gives "BaseColor", or "BaseColor2".
    static std::string MakeUniqueName(const MaterialGraphSource& source, std::string_view wanted);

    // Of a parameter or a texture, and of the nodes that read it. false if to is not valid or is taken.
    static bool Rename(MaterialGraphSource& source, std::string_view from, std::string_view to);

    // To another place of its list, parameters or textures; beyond the end it goes last. The order is what the editor and
    // the instances show, and does not change the shader. false if there is none or it already is there.
    static bool Move(MaterialGraphSource& source, std::string_view name, std::size_t index);

    // Together with the nodes that read it.
    static bool Remove(MaterialGraphSource& source, std::string_view name);

    // Turns a node "Constant.*" into a new public parameter with its value, keeping its connections. Returns its name.
    static std::string Promote(MaterialGraphSource& source, core::NodeId constant, std::string_view wantedName);

    // What dropping an image on the canvas does: a new texture, the node that reads it and the one that samples it, connected.
    // Returns its name. path: as in MaterialSourceTexture.
    static std::string AddTexture(MaterialGraphSource& source, std::string_view path, core::MaterialTextureUsage usage,
                                  const glm::vec2& position);

    // Replaces the output node by that of another base. The connections of the fields with the same name and a compatible type
    // stay.
    static bool SetShaderBase(MaterialGraphSource& source, std::string_view shaderBase);
};

} // namespace reality::assetmeta
