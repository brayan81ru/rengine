#pragma once

namespace reality::assetmeta
{

class MaterialNodeBuilder;

// The nodes of the categories Math and UV.
class MaterialMathNodes
{
public:
    MaterialMathNodes() = delete;

    static void Register(MaterialNodeBuilder& builder);
};

} // namespace reality::assetmeta
