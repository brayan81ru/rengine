#include <Mesh/AffineTransform.h>

#include <cstddef>

namespace reality::cooker
{

AffineTransform::AffineTransform() noexcept
    : m_rows{{{1.0, 0.0, 0.0, 0.0}, {0.0, 1.0, 0.0, 0.0}, {0.0, 0.0, 1.0, 0.0}}}
{
}

AffineTransform::AffineTransform(const std::array<std::array<double, 4>, 3>& rows) noexcept
    : m_rows(rows)
{
}

AffineTransform AffineTransform::Combine(const AffineTransform& local) const noexcept
{
    std::array<std::array<double, 4>, 3> rows{};
    for (std::size_t r = 0; r < 3; ++r)
    {
        for (std::size_t c = 0; c < 4; ++c)
        {
            rows[r][c] = m_rows[r][0] * local.m_rows[0][c] + m_rows[r][1] * local.m_rows[1][c] +
                         m_rows[r][2] * local.m_rows[2][c];
        }
        rows[r][3] += m_rows[r][3];
    }
    return AffineTransform(rows);
}

double AffineTransform::Determinant() const noexcept
{
    const auto& m = m_rows;
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
           m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

std::array<double, 3> AffineTransform::TransformPoint(const std::array<double, 3>& point) const noexcept
{
    std::array<double, 3> result = TransformVector(point);
    for (std::size_t r = 0; r < 3; ++r)
    {
        result[r] += m_rows[r][3];
    }
    return result;
}

std::array<double, 3> AffineTransform::TransformVector(const std::array<double, 3>& vector) const noexcept
{
    std::array<double, 3> result{};
    for (std::size_t r = 0; r < 3; ++r)
    {
        result[r] = m_rows[r][0] * vector[0] + m_rows[r][1] * vector[1] + m_rows[r][2] * vector[2];
    }
    return result;
}

std::array<double, 3> AffineTransform::TransformNormal(const std::array<double, 3>& normal) const noexcept
{
    const double sign = IsMirrored() ? -1.0 : 1.0;
    std::array<double, 3> result{};
    for (std::size_t r = 0; r < 3; ++r)
    {
        const std::size_t r1 = (r + 1) % 3;
        const std::size_t r2 = (r + 2) % 3;
        for (std::size_t c = 0; c < 3; ++c)
        {
            const std::size_t c1 = (c + 1) % 3;
            const std::size_t c2 = (c + 2) % 3;
            result[r] += sign * (m_rows[r1][c1] * m_rows[r2][c2] - m_rows[r1][c2] * m_rows[r2][c1]) * normal[c];
        }
    }
    return result;
}

} // namespace reality::cooker
