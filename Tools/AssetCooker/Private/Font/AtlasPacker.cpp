#include <Font/AtlasPacker.h>

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <vector>

namespace reality::cooker
{

namespace
{

constexpr std::uint32_t kGap = 1;

bool Place(std::span<const glm::uvec2> sizes, const std::vector<std::size_t>& order, AtlasLayout& layout)
{
    std::uint64_t x = 0;
    std::uint64_t y = 0;
    std::uint64_t shelfHeight = 0;
    for (const std::size_t index : order)
    {
        const glm::uvec2 size = sizes[index];
        if (x + size.x > layout.width)
        {
            x = 0;
            y += shelfHeight + kGap;
            shelfHeight = 0;
        }
        if (size.x > layout.width || y + size.y > layout.height)
        {
            return false;
        }
        layout.positions[index] = {static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y)};
        x += std::uint64_t{size.x} + kGap;
        shelfHeight = std::max<std::uint64_t>(shelfHeight, size.y);
    }
    return true;
}

} // namespace

std::optional<AtlasLayout> AtlasPacker::Pack(std::span<const glm::uvec2> sizes, std::uint32_t maxDimension)
{
    std::vector<std::size_t> order;
    for (std::size_t i = 0; i < sizes.size(); ++i)
    {
        if (sizes[i].x != 0 && sizes[i].y != 0)
        {
            order.push_back(i);
        }
    }
    // The index breaks the ties, so the order does not depend on the sort algorithm.
    std::sort(order.begin(), order.end(), [&sizes](std::size_t a, std::size_t b) {
        if (sizes[a].y != sizes[b].y)
        {
            return sizes[a].y > sizes[b].y;
        }
        return sizes[a].x != sizes[b].x ? sizes[a].x > sizes[b].x : a < b;
    });

    AtlasLayout layout;
    layout.positions.assign(sizes.size(), glm::uvec2{0});
    for (std::uint64_t side = 1; side <= maxDimension; side *= 2)
    {
        for (const std::uint64_t width : {side, side * 2})
        {
            if (width > maxDimension)
            {
                continue;
            }
            layout.width = static_cast<std::uint32_t>(width);
            layout.height = static_cast<std::uint32_t>(side);
            if (Place(sizes, order, layout))
            {
                return layout;
            }
        }
    }
    return std::nullopt;
}

} // namespace reality::cooker
