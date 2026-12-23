#pragma once

#include <Material/MaterialTextureSlot.h>

#include <string_view>

namespace reality::cooker
{

class CorePbrSlot
{
public:
    // Name in Core_PBR of the texture that a slot of a source material fills. A bump map fills the normal one.
    static std::string_view GetTextureName(MaterialTextureSlot slot) noexcept;
};

} // namespace reality::cooker
