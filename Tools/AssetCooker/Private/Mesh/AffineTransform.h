#pragma once

#include <array>

namespace reality::cooker
{

// Transform of a node, in double precision: a 3x3 linear part and a translation. It only adds,
// multiplies, divides and takes square roots, which give the same bits on every platform.
class AffineTransform
{
public:
    AffineTransform() noexcept; // Identity.
    // Rows of a 3x4 matrix, the translation in the last column.
    explicit AffineTransform(const std::array<std::array<double, 4>, 3>& rows) noexcept;

    // This transform applied after local: parent * local.
    AffineTransform Combine(const AffineTransform& local) const noexcept;

    double Determinant() const noexcept;
    // True if it turns triangles inside out, so that their winding has to be reversed.
    bool IsMirrored() const noexcept { return Determinant() < 0.0; }

    std::array<double, 3> TransformPoint(const std::array<double, 3>& point) const noexcept;
    std::array<double, 3> TransformVector(const std::array<double, 3>& vector) const noexcept;
    // Direction of a normal: by the cofactor matrix, which is the inverse transpose times the
    // determinant, with the sign of it undone. Not normalized.
    std::array<double, 3> TransformNormal(const std::array<double, 3>& normal) const noexcept;

private:
    std::array<std::array<double, 4>, 3> m_rows;
};

} // namespace reality::cooker
