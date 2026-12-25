#pragma once

namespace reality::assetmeta
{

class MaterialNodeBuilder;

// The nodes of the categories Constant, Parameter, Texture and Input. Those of parameters and textures need a
// MaterialGraphContext as the user data of the session.
class MaterialValueNodes
{
public:
    MaterialValueNodes() = delete;

    static void Register(MaterialNodeBuilder& builder);
};

} // namespace reality::assetmeta
