#pragma once

#include <RealityCore/Math/Glm.h>

#include <concepts>

namespace reality::core
{

template <class T>
struct CurvePointTraits
{
    using Scalar = typename T::value_type;
};

template <>
struct CurvePointTraits<float>
{
    using Scalar = float;
};

template <>
struct CurvePointTraits<double>
{
    using Scalar = double;
};

// Type of the components.
template <class T>
using CurveScalar = typename CurvePointTraits<T>::Scalar;

// Types that the curves are compiled for. World positions use glm::dvec3.
template <class T>
concept CurvePoint = std::same_as<T, float> || std::same_as<T, double> || std::same_as<T, glm::vec2>
    || std::same_as<T, glm::vec3> || std::same_as<T, glm::vec4> || std::same_as<T, glm::dvec3>;

// Those with a length in space.
template <class T>
concept SpatialCurvePoint = std::same_as<T, glm::vec2> || std::same_as<T, glm::vec3> || std::same_as<T, glm::dvec3>;

} // namespace reality::core
