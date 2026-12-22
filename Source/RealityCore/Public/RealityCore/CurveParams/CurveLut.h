#pragma once

#include <RealityCore/CurveParams/CurveKey.h>
#include <RealityCore/CurveParams/CurveLutDesc.h>
#include <RealityCore/CurveParams/CurveLutInfo.h>
#include <RealityCore/Math/Glm.h>

#include <span>
#include <vector>

namespace reality::core
{

struct ColorGradient;
template <CurveParamValue T>
class ParameterCurve;

// A curve sampled at equal intervals, first and last keys included, for the GPU. Core only makes the data: the
// renderer uploads it, alone or packed with others.
//
// A jump of the curve (Constant interpolation) becomes a ramp one texel interval wide. The error is not measured in
// the intervals that contain one.
//
// The same curve and description give the same bytes on every platform: the cooker can store them.
// A value type, immutable once baked: safe to read from any thread.
class CurveLut
{
public:
    // Uses the lowest power of two of texels that fulfils the error, or the maximum if none does or if the curve has
    // jumps, so that their ramps are as narrow as possible. The curve must be
    // valid. Without keys, or with one, all the texels are its value.
    // Channels that T does not have are 0, and 1 for the fourth one.
    template <CurveParamValue T>
    [[nodiscard]] static CurveLut Bake(const ParameterCurve<T>& curve, const CurveLutDesc& desc);

    // Its two curves may have different limits and extrapolation: the LUT goes from the lowest start to the highest
    // end, and uses the extrapolation of the colors, or that of the opacity if there are no colors. Outside those
    // limits it is only equal to the gradient if both curves have the same ones.
    [[nodiscard]] static CurveLut Bake(const ColorGradient& gradient, const CurveLutDesc& desc);

    // From the CVars sys.CurveLut.MaxTexels and sys.CurveLut.MaxError, whose defaults are those of CurveLutDesc.
    static CurveLutDesc GetConfiguredDesc();

    const CurveLutInfo& GetInfo() const noexcept { return m_info; }
    std::span<const glm::vec4> GetTexels() const noexcept { return m_texels; }

    // The error reached, as CurveLutDesc::m_maxError. Greater than it if there were not enough texels.
    float GetMaxError() const noexcept { return m_maxError; }

    // Reference of what a shader computes, see CurveLutInfo. A NaN time counts as the start.
    glm::vec4 Sample(float time) const noexcept;

private:
    CurveLut() = default;

    CurveLutInfo m_info;
    std::vector<glm::vec4> m_texels;
    float m_maxError = 0.0f;
};

extern template CurveLut CurveLut::Bake(const ParameterCurve<float>& curve, const CurveLutDesc& desc);
extern template CurveLut CurveLut::Bake(const ParameterCurve<glm::vec2>& curve, const CurveLutDesc& desc);
extern template CurveLut CurveLut::Bake(const ParameterCurve<glm::vec3>& curve, const CurveLutDesc& desc);
extern template CurveLut CurveLut::Bake(const ParameterCurve<glm::vec4>& curve, const CurveLutDesc& desc);

} // namespace reality::core
