#pragma once

namespace reality::assetmeta
{

class MaterialNodeBuilder;

// Curve.Sample and Gradient.Sample: the curve of the node is baked with core::CurveLut into constants of the shader,
// so changing it compiles.
class MaterialCurveNodes
{
public:
    MaterialCurveNodes() = delete;

    static void Register(MaterialNodeBuilder& builder);
};

} // namespace reality::assetmeta
