#pragma once

namespace reality::assetmeta
{

class MaterialNodeBuilder;

// The nodes of the categories Vector and Color, and those of Texture that work on values already sampled.
class MaterialVectorNodes
{
public:
    MaterialVectorNodes() = delete;

    static void Register(MaterialNodeBuilder& builder);
};

} // namespace reality::assetmeta
