#include <RealityCore/Curves/ArcLengthSpline.h>

#include "Curves/CurvePointMath.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace reality::core
{
namespace
{

// Five point Gauss-Legendre quadrature on [-1, 1]: M. Abramowitz, I. Stegun, "Handbook of Mathematical Functions",
// table 25.4.
constexpr std::array<double, 5> kNodes = {-0.9061798459386640, -0.5384693101056831, 0.0, 0.5384693101056831,
                                          0.9061798459386640};
constexpr std::array<double, 5> kWeights = {0.2369268850561891, 0.4786286704993665, 0.5688888888888889,
                                            0.4786286704993665, 0.2369268850561891};

// At least two halvings, so that a lucky agreement of both estimates does not stop it at once.
constexpr int kMinDepth = 2;
constexpr int kMaxDepth = 16;
constexpr int kMaxSolverSteps = 64;

// Speed of a segment, from the differences of its control points in double precision.
class SegmentSpeed
{
public:
    template <SpatialCurvePoint T>
    explicit SegmentSpeed(const CubicBezier<T>& segment) noexcept
        : m_d0(ToDVec3(segment.m_points[1]) - ToDVec3(segment.m_points[0]))
        , m_d1(ToDVec3(segment.m_points[2]) - ToDVec3(segment.m_points[1]))
        , m_d2(ToDVec3(segment.m_points[3]) - ToDVec3(segment.m_points[2]))
    {
    }

    double At(double t) const noexcept
    {
        const double s = 1.0 - t;
        const glm::dvec3 derivative = (m_d0 * (s * s) + m_d1 * (2.0 * s * t) + m_d2 * (t * t)) * 3.0;
        return std::sqrt(glm::dot(derivative, derivative));
    }

    double Length(double from, double to) const noexcept
    {
        const double center = (from + to) * 0.5;
        const double half = (to - from) * 0.5;
        double sum = 0.0;
        for (std::size_t i = 0; i < kNodes.size(); ++i)
        {
            sum += kWeights[i] * At(center + half * kNodes[i]);
        }
        return sum * half;
    }

private:
    glm::dvec3 m_d0;
    glm::dvec3 m_d1;
    glm::dvec3 m_d2;
};

struct TableBuilder
{
    const SegmentSpeed& m_speed;
    double m_segment;
    double m_tolerance;
    double m_averageLength; // Of a segment.
    std::vector<double>& m_parameters;
    std::vector<double>& m_distances;

    void Add(double from, double to, double whole, int depth)
    {
        const double middle = (from + to) * 0.5;
        const double left = m_speed.Length(from, middle);
        const double right = m_speed.Length(middle, to);
        const double sum = left + right;
        const double bound = 0.5 * m_tolerance * std::max(sum, m_averageLength * (to - from));

        // Written so that an overflow, which gives NaN, also ends the subdivision.
        if (depth >= kMinDepth && (depth >= kMaxDepth || !(std::abs(sum - whole) > bound)))
        {
            Push(middle, left);
            Push(to, right);
            return;
        }
        Add(from, middle, left, depth + 1);
        Add(middle, to, right, depth + 1);
    }

    void Push(double t, double length)
    {
        m_parameters.push_back(m_segment + t);
        m_distances.push_back(m_distances.back() + length);
    }
};

// Last index whose value is not greater than the one given. values starts at or below it and ends above it.
std::size_t FindPiece(const std::vector<double>& values, double value) noexcept
{
    const auto upper = std::upper_bound(values.begin(), values.end(), value);
    return static_cast<std::size_t>(upper - values.begin()) - 1;
}

double Reduce(double value, double maximum, bool isClosed) noexcept
{
    if (isClosed && maximum > 0.0)
    {
        value = std::fmod(value, maximum);
        value = value < 0.0 ? value + maximum : value;
        value = value >= maximum ? 0.0 : value;
    }
    return value > 0.0 ? std::min(value, maximum) : 0.0; // Also NaN.
}

} // namespace

template <SpatialCurvePoint T>
ArcLengthSpline<T>::ArcLengthSpline(Spline<T> spline, double relativeTolerance)
    : m_spline(std::move(spline))
    , m_tolerance(std::isnan(relativeTolerance) ? kDefaultTolerance : std::clamp(relativeTolerance, 1.0e-12, 1.0e-1))
{
    const auto segments = m_spline.GetSegments();

    double estimate = 0.0;
    for (const CubicBezier<T>& segment : segments)
    {
        estimate += SegmentSpeed(segment).Length(0.0, 1.0);
    }

    m_parameters.push_back(0.0);
    m_distances.push_back(0.0);
    for (std::size_t i = 0; i < segments.size(); ++i)
    {
        const SegmentSpeed speed(segments[i]);
        TableBuilder builder{speed,
                             static_cast<double>(i),
                             m_tolerance,
                             estimate / static_cast<double>(segments.size()),
                             m_parameters,
                             m_distances};
        builder.Add(0.0, 1.0, speed.Length(0.0, 1.0), 0);
    }
}

template <SpatialCurvePoint T>
double ArcLengthSpline<T>::GetLength() const noexcept
{
    return m_distances.back();
}

template <SpatialCurvePoint T>
double ArcLengthSpline<T>::ToDistance(double u) const noexcept
{
    const double maximum = m_spline.GetMaxParameter();
    u = Reduce(u, maximum, m_spline.IsClosed());
    if (u <= 0.0)
    {
        return 0.0;
    }
    if (u >= maximum)
    {
        return GetLength();
    }

    const std::size_t piece = FindPiece(m_parameters, u);
    const auto segments = m_spline.GetSegments();
    const std::size_t segment = std::min(static_cast<std::size_t>(m_parameters[piece]), segments.size() - 1);
    const double start = static_cast<double>(segment);
    const double length = SegmentSpeed(segments[segment]).Length(m_parameters[piece] - start, u - start);
    return std::clamp(m_distances[piece] + length, m_distances[piece], m_distances[piece + 1]);
}

template <SpatialCurvePoint T>
double ArcLengthSpline<T>::ToParameter(double distance) const noexcept
{
    const double length = GetLength();
    distance = Reduce(distance, length, m_spline.IsClosed());
    if (distance <= 0.0)
    {
        return 0.0;
    }
    if (distance >= length)
    {
        return m_spline.GetMaxParameter();
    }

    const std::size_t piece = FindPiece(m_distances, distance);
    const auto segments = m_spline.GetSegments();
    const std::size_t segment = std::min(static_cast<std::size_t>(m_parameters[piece]), segments.size() - 1);
    const double start = static_cast<double>(segment);
    const SegmentSpeed speed(segments[segment]);

    const double from = m_parameters[piece] - start;
    const double to = m_parameters[piece + 1] - start;
    const double target = distance - m_distances[piece];

    // Newton inside a bracket that only shrinks.
    double low = from;
    double high = to;
    double t = from + (to - from) * (target / (m_distances[piece + 1] - m_distances[piece]));
    for (int step = 0; step < kMaxSolverSteps; ++step)
    {
        const double error = speed.Length(from, t) - target;
        if (error == 0.0)
        {
            break;
        }
        (error > 0.0 ? high : low) = t;

        const double derivative = speed.At(t);
        double next = derivative > 0.0 ? t - error / derivative : low;
        if (!(next > low && next < high))
        {
            next = (low + high) * 0.5;
        }
        if (std::abs(next - t) <= 1.0e-15)
        {
            t = next;
            break;
        }
        t = next;
    }
    return start + t;
}

template class ArcLengthSpline<glm::vec2>;
template class ArcLengthSpline<glm::vec3>;
template class ArcLengthSpline<glm::dvec3>;

} // namespace reality::core
