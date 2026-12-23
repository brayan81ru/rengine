#pragma once

#include <Cook/CookReport.h>
#include <Material/SourceMaterial.h>

#include <cstddef>
#include <optional>
#include <span>

namespace reality::cooker
{

// Parses the JSON of a .rmaterial or a .rmatinst, which is untrusted.
class MaterialSourceReader
{
public:
    // Empty, with the reasons in the report, if the text is not valid JSON, has an unknown or repeated key, or a value
    // of the wrong kind. What depends on the shader or on other files is not checked here.
    static std::optional<SourceMaterial> Read(std::span<const std::byte> text, bool isInstance, CookReport& report);
};

} // namespace reality::cooker
