#pragma once

#include <RealityCore/NodeGraph/ICodeLanguage.h>

namespace reality::assetmeta
{

// The syntax of HLSL for core::GraphCodeSession, with the pin types of MaterialNodeLibrary.
//
// Conversions: a Float is repeated in every component; a longer vector loses its last components; a shorter one, other than
// a Float, gets zeros, and 1 in the fourth one, so a color without alpha is opaque.
//
// Stateless. Threads: safe from any thread.
class HlslLanguage final : public core::ICodeLanguage
{
public:
    // Empty for a number that is not finite, and for textures.
    std::optional<std::string> FormatLiteral(const core::PinType& type, const core::GraphValue& value) const override;
    std::optional<std::string> Convert(const core::PinType& from, const core::PinType& to,
                                       std::string_view expression) const override;
    std::string DeclareVariable(const core::PinType& type, std::string_view name,
                                std::string_view expression) const override;
};

} // namespace reality::assetmeta
