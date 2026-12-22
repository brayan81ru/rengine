#pragma once

#include <RealityCore/Math/Glm.h>
#include <RealityEditorUI/Widgets/EditResult.h>

namespace reality::editorui
{

// A swatch with its hexadecimal code, which opens a picker. An edit lasts from the first change in the picker until it is
// closed; Escape cancels it.
//
// value: linear with the primaries of sRGB, as all the colors of the engine, not premultiplied. The swatch, the code and
// the picker are sRGB. Only a change of the user is written, so drawing the field does not round the value.
//
// isHdr: components above 1 are allowed, as in an emissive color. Without it, they are limited to [0, 1] when edited.
// All the components change together. See NumericField for id, isMixed and the threads.
EditResult ColorField(const char* id, glm::vec3& value, bool isHdr = false, bool isMixed = false);
EditResult ColorField(const char* id, glm::vec4& value, bool isHdr = false, bool isMixed = false); // With alpha.

} // namespace reality::editorui
