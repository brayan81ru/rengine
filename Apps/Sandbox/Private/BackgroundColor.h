#pragma once

#include <RealityCore/Math/Glm.h>

namespace reality::sandbox
{

class BackgroundColor
{
public:
    // Linear RGB of a color chosen as HSV in sRGB space, where equal steps look more even. The sRGB
    // back buffer encodes it again. hue in degrees, any value; the rest is clamped to [0, 1].
    static glm::vec3 ToLinear(float hue, float saturation, float value) noexcept;
};

} // namespace reality::sandbox
