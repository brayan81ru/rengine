#pragma once

#include <RealityCore/CurveParams/CurveExtrapolation.h>
#include <RealityCore/CurveParams/CurveKey.h>
#include <RealityCore/Math/Glm.h>

#include <cstddef>
#include <span>
#include <string_view>
#include <vector>

namespace reality::core
{

class TypeRegistry;

// A value that depends on a time, defined by keys: the parameters of materials, particles, animation and
// post-processing. It is reflected, so components and assets hold it as a property.
//
// Evaluation gives the same bits on every platform. At the time of a key it is exactly its value.
//
// A value type. Threads: not synchronized; const functions are safe from any thread while nobody changes it.
template <CurveParamValue T>
class ParameterCurve
{
public:
    // Replaces the keys, sorting them by time. Returns false, and changes nothing, if some number is not finite, two
    // keys have the same time or an interpolation is unknown.
    bool SetKeys(std::vector<CurveKey<T>> keys);

    // Replaces the key with the same time, if any. false if some number is not finite.
    bool AddKey(const CurveKey<T>& key);
    void RemoveKey(std::size_t index); // Must exist.

    void SetExtrapolation(CurveExtrapolation before, CurveExtrapolation after) noexcept;
    CurveExtrapolation GetExtrapolationBefore() const noexcept { return m_before; }
    CurveExtrapolation GetExtrapolationAfter() const noexcept { return m_after; }

    std::span<const CurveKey<T>> GetKeys() const noexcept { return m_keys; } // By increasing time.
    float GetStartTime() const noexcept; // Of the first key. Zero without keys.
    float GetEndTime() const noexcept;

    // Zero without keys; the only value with one. A NaN time gives the first value.
    // Binary search: O(log keys). It never allocates.
    T Evaluate(float time) const noexcept;

    // Whether the keys fulfil what SetKeys requires. Deserialization does not check it: call it after loading a curve
    // from an untrusted file. Evaluate is memory safe in any case, but the value of an invalid curve is unspecified.
    bool IsValid() const noexcept;

    // For CurveParamTypes, which calls it with the name of each type.
    static void RegisterType(TypeRegistry& registry, std::string_view keyName, std::string_view curveName);

private:
    std::vector<CurveKey<T>> m_keys;
    CurveExtrapolation m_before = CurveExtrapolation::Clamp;
    CurveExtrapolation m_after = CurveExtrapolation::Clamp;
};

extern template class ParameterCurve<float>;
extern template class ParameterCurve<glm::vec2>;
extern template class ParameterCurve<glm::vec3>;
extern template class ParameterCurve<glm::vec4>;

} // namespace reality::core
