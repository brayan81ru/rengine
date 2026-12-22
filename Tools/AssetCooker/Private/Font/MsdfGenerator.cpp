#include <Font/MsdfGenerator.h>

#include <msdfgen.h>

#include <core/ShapeDistanceFinder.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace reality::cooker
{

namespace
{

// Radians between two edges above which they meet in a corner: the value that msdfgen recommends.
constexpr double kCornerAngle = 3.0;

// The cubic solver of msdfgen uses acos, cos and pow, whose last bit changes between platforms, and a texel on
// the edge falls exactly between two 8 bit values. Rounding to this first gives the same byte everywhere.
constexpr float kSnapSteps = 65536.0f;

msdfgen::Shape ToShape(const ImportedGlyph& glyph, double emSize)
{
    msdfgen::Shape shape;
    const auto point = [emSize](const glm::dvec2& value) {
        return msdfgen::Point2(value.x * emSize, value.y * emSize);
    };
    for (const std::vector<GlyphSegment>& segments : glyph.contours)
    {
        msdfgen::Contour& contour = shape.addContour();
        msdfgen::Point2 start = point(segments.back().end);
        for (const GlyphSegment& segment : segments)
        {
            const msdfgen::Point2 end = point(segment.end);
            switch (segment.controlCount)
            {
            case 0:
                contour.addEdge(msdfgen::EdgeHolder(start, end));
                break;
            case 1:
                contour.addEdge(msdfgen::EdgeHolder(start, point(segment.control0), end));
                break;
            default:
                contour.addEdge(msdfgen::EdgeHolder(start, point(segment.control0), point(segment.control1), end));
                break;
            }
            start = end;
        }
    }
    return shape;
}

// TrueType and CFF outlines go in opposite directions. All the contours are reversed together, so that holes and
// overlaps keep their winding: msdfgen::Shape::orientContours assumes that no contours overlap. Same test as the
// msdfgen program: a point outside of the bounds must have a negative distance.
void Orient(msdfgen::Shape& shape)
{
    const msdfgen::Shape::Bounds bounds = shape.getBounds();
    const msdfgen::Point2 outside(bounds.l - (bounds.r - bounds.l) - 1.0, bounds.b - (bounds.t - bounds.b) - 1.0);
    if (msdfgen::SimpleTrueShapeDistanceFinder::oneShotDistance(shape, outside) > 0.0)
    {
        for (msdfgen::Contour& contour : shape.contours)
        {
            contour.reverse();
        }
    }
}

} // namespace

GlyphBitmap MsdfGenerator::Generate(const ImportedGlyph& glyph, const FontSettings& settings)
{
    GlyphBitmap bitmap;
    if (glyph.contours.empty())
    {
        return bitmap;
    }
    const double emSize = settings.emSize;
    const double range = settings.distanceRange;
    msdfgen::Shape shape = ToShape(glyph, emSize);
    shape.normalize();
    Orient(shape);
    msdfgen::edgeColoringSimple(shape, kCornerAngle);

    const msdfgen::Shape::Bounds bounds = shape.getBounds();
    // Half of the range of margin on each side, rounded up to whole texels.
    const int width = std::max(1, static_cast<int>(std::ceil(bounds.r - bounds.l + range)));
    const int height = std::max(1, static_cast<int>(std::ceil(bounds.t - bounds.b + range)));
    const double left = (bounds.l + bounds.r - width) * 0.5;
    const double bottom = (bounds.b + bounds.t - height) * 0.5;

    msdfgen::Bitmap<float, 3> field(width, height);
    const msdfgen::SDFTransformation transformation(
        msdfgen::Projection(msdfgen::Vector2(1.0), msdfgen::Vector2(-left, -bottom)),
        msdfgen::DistanceMapping(msdfgen::Range(range)));
    msdfgen::generateMSDF(field, shape, transformation);

    bitmap.width = static_cast<std::uint32_t>(width);
    bitmap.height = static_cast<std::uint32_t>(height);
    bitmap.planeMin = glm::vec2(static_cast<float>(left / emSize), static_cast<float>(bottom / emSize));
    bitmap.planeMax = bitmap.planeMin + glm::vec2(static_cast<float>(width / emSize),
                                                  static_cast<float>(height / emSize));
    bitmap.rgb.reserve(std::size_t{bitmap.width} * bitmap.height * 3);
    for (int y = height - 1; y >= 0; --y) // The rows of msdfgen go up.
    {
        for (int x = 0; x < width; ++x)
        {
            const float* const texel = field(x, y);
            for (int c = 0; c < 3; ++c)
            {
                const float value = std::isfinite(texel[c]) ? std::clamp(texel[c], 0.0f, 1.0f) : 0.0f;
                bitmap.rgb.push_back(std::floor(value * kSnapSteps + 0.5f) / kSnapSteps);
            }
        }
    }
    return bitmap;
}

} // namespace reality::cooker
