#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityEditorUI/Widgets/EditResult.h>
#include <RealityEditorUI/Widgets/NumericFieldDesc.h>

#include <cstdint>

namespace reality::editorui
{

// A NumericField for each component, in one row, with the letter of its axis in its color. desc is for all of them, without
// slider: its soft range is ignored.
//
// mixedComponents: bit i, component i has different values. EditResult::changedComponents tells which one to write, so
// that editing X of several objects leaves their Y alone.
//
// Instances: 2, 3 and 4 components of float, double and std::int32_t. See NumericField for the rest.
template <glm::length_t Size, NumericValue T>
EditResult VectorField(const char* id, glm::vec<Size, T, glm::defaultp>& value, const NumericFieldDesc<T>& desc = {},
                       std::uint8_t mixedComponents = 0);

} // namespace reality::editorui
