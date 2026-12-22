#include <Texture/SrgbTransfer.h>

#include <algorithm>
#include <array>

namespace reality::cooker
{

namespace
{

double Linear(double encoded) noexcept
{
    if (encoded <= 0.04045)
    {
        return encoded / 12.92;
    }
    const double y = (encoded + 0.055) / 1.055;
    const double square = y * y; // y^2.4 = y^2 * (y^2)^(1/5)
    double root = 1.0;
    for (int i = 0; i < 40; ++i)
    {
        const double fourth = root * root * root * root;
        root -= (fourth * root - square) / (5.0 * fourth);
    }
    return square * root;
}

// Linear values halfway, in encoded space, between each code and the next one.
const std::array<float, 255>& Thresholds() noexcept
{
    static const std::array<float, 255> table = [] {
        std::array<float, 255> values{};
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            values[i] = static_cast<float>(Linear((static_cast<double>(i) + 0.5) / 255.0));
        }
        return values;
    }();
    return table;
}

} // namespace

float SrgbTransfer::ToLinear(float encoded) noexcept
{
    return static_cast<float>(Linear(static_cast<double>(std::clamp(encoded, 0.0f, 1.0f))));
}

std::uint8_t SrgbTransfer::Encode(float linear) noexcept
{
    const auto& thresholds = Thresholds();
    return static_cast<std::uint8_t>(std::upper_bound(thresholds.begin(), thresholds.end(), linear) -
                                     thresholds.begin());
}

} // namespace reality::cooker
