#pragma once

#include <Cook/CookReport.h>
#include <Import/SourceFormat.h>
#include <Material/ImportedMaterial.h>

#include <optional>

struct aiMaterial;

namespace reality::cooker
{

class MaterialImporter
{
public:
    // Empty result, with the reason in the report, if the material has values that cannot be written.
    // The textures of the slots of Core_PBR are listed by their reference; the others are reported.
    static std::optional<ImportedMaterial> Import(const aiMaterial& material, std::size_t index,
                                                  SourceFormat format, CookReport& report);
};

} // namespace reality::cooker
