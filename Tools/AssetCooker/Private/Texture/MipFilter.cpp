#include <Texture/MipFilter.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace reality::cooker
{

namespace
{

// A source index and how much of it a target texel covers, in units of 1/targetSize of a source one.
struct Span
{
    std::uint32_t first = 0;
    std::uint32_t last = 0;
};

Span Covered(std::uint32_t target, std::uint32_t sourceSize, std::uint32_t targetSize) noexcept
{
    const std::uint64_t begin = std::uint64_t{target} * sourceSize;
    return {static_cast<std::uint32_t>(begin / targetSize),
            static_cast<std::uint32_t>((begin + sourceSize - 1) / targetSize)};
}

double Weight(std::uint32_t source, std::uint32_t target, std::uint32_t sourceSize, std::uint32_t targetSize) noexcept
{
    const std::uint64_t begin = std::max(std::uint64_t{source} * targetSize, std::uint64_t{target} * sourceSize);
    const std::uint64_t end =
        std::min((std::uint64_t{source} + 1) * targetSize, (std::uint64_t{target} + 1) * sourceSize);
    return static_cast<double>(end - begin);
}

} // namespace

MipImage MipFilter::Halve(const MipImage& source, bool alphaWeighted)
{
    MipImage result;
    result.width = std::max(source.width / 2, 1u);
    result.height = std::max(source.height / 2, 1u);
    result.rgba.resize(static_cast<std::size_t>(result.width) * result.height * 4);
    const double area = static_cast<double>(source.width) * static_cast<double>(source.height);
    for (std::uint32_t y = 0; y < result.height; ++y)
    {
        const Span rows = Covered(y, source.height, result.height);
        for (std::uint32_t x = 0; x < result.width; ++x)
        {
            const Span columns = Covered(x, source.width, result.width);
            double plain[4] = {};
            double weighted[3] = {};
            for (std::uint32_t sy = rows.first; sy <= rows.last; ++sy)
            {
                const double rowWeight = Weight(sy, y, source.height, result.height);
                for (std::uint32_t sx = columns.first; sx <= columns.last; ++sx)
                {
                    const double weight = rowWeight * Weight(sx, x, source.width, result.width);
                    const float* texel = source.rgba.data() + (std::size_t{sy} * source.width + sx) * 4;
                    for (int c = 0; c < 4; ++c)
                    {
                        plain[c] += weight * static_cast<double>(texel[c]);
                    }
                    for (int c = 0; c < 3; ++c)
                    {
                        weighted[c] += weight * static_cast<double>(texel[c]) * static_cast<double>(texel[3]);
                    }
                }
            }
            float* target = result.rgba.data() + (std::size_t{y} * result.width + x) * 4;
            for (int c = 0; c < 4; ++c)
            {
                target[c] = static_cast<float>(plain[c] / area);
            }
            if (alphaWeighted && plain[3] > 0.0)
            {
                for (int c = 0; c < 3; ++c)
                {
                    target[c] = static_cast<float>(weighted[c] / plain[3]);
                }
            }
        }
    }
    return result;
}

void MipFilter::Renormalize(MipImage& normals)
{
    for (std::size_t i = 0; i + 3 < normals.rgba.size(); i += 4)
    {
        float* n = normals.rgba.data() + i;
        const double x = static_cast<double>(n[0]);
        const double y = static_cast<double>(n[1]);
        const double z = static_cast<double>(n[2]);
        const double length = std::sqrt(x * x + y * y + z * z);
        if (!(length > 1.0e-6))
        {
            n[0] = 0.0f;
            n[1] = 0.0f;
            n[2] = 1.0f;
            continue;
        }
        n[0] = static_cast<float>(x / length);
        n[1] = static_cast<float>(y / length);
        n[2] = static_cast<float>(z / length);
    }
}

} // namespace reality::cooker
