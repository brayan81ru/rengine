#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityCore/NodeGraph/GraphObject.h>
#include <RealityCore/NodeGraph/GraphValueType.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include <variant>

namespace reality::core
{

// Constant of a node, and what flows through a value pin when a GraphProgram runs.
// The index of each alternative is its GraphValueType.
using GraphValue = std::variant<std::monostate, bool, std::int64_t, float, double, glm::vec2, glm::vec3, glm::vec4,
                                glm::dvec3, glm::quat, std::string, GraphObject>;

constexpr GraphValueType GetGraphValueType(const GraphValue& value) noexcept
{
    return static_cast<GraphValueType>(value.index());
}

template <GraphValueType Type>
using GraphValueAlternative = std::variant_alternative_t<static_cast<std::size_t>(Type), GraphValue>;

static_assert(std::variant_size_v<GraphValue> == static_cast<std::size_t>(GraphValueType::Object) + 1);
static_assert(std::is_same_v<GraphValueAlternative<GraphValueType::Bool>, bool>);
static_assert(std::is_same_v<GraphValueAlternative<GraphValueType::Int>, std::int64_t>);
static_assert(std::is_same_v<GraphValueAlternative<GraphValueType::Float>, float>);
static_assert(std::is_same_v<GraphValueAlternative<GraphValueType::Double>, double>);
static_assert(std::is_same_v<GraphValueAlternative<GraphValueType::Vec2>, glm::vec2>);
static_assert(std::is_same_v<GraphValueAlternative<GraphValueType::Vec3>, glm::vec3>);
static_assert(std::is_same_v<GraphValueAlternative<GraphValueType::Vec4>, glm::vec4>);
static_assert(std::is_same_v<GraphValueAlternative<GraphValueType::DVec3>, glm::dvec3>);
static_assert(std::is_same_v<GraphValueAlternative<GraphValueType::Quat>, glm::quat>);
static_assert(std::is_same_v<GraphValueAlternative<GraphValueType::String>, std::string>);

} // namespace reality::core
