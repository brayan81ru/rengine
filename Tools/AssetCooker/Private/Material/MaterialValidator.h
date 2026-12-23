#pragma once

#include <Cook/CookReport.h>
#include <Material/MaterialParameterValue.h>
#include <Material/SourceMaterial.h>

#include <RealityCore/Material/MaterialShaderDesc.h>

#include <optional>
#include <vector>

namespace reality::cooker
{

class MaterialValidator
{
public:
    // Checks the names and types of the parameters, textures and options of a source against its shader, which is the
    // one of the master for an instance. The parameters with their types, or empty with the reasons in the report.
    // The runtime ignores with a warning what does not match; a source written by hand is an error.
    static std::optional<std::vector<MaterialParameterValue>> Check(const SourceMaterial& material,
                                                                    const core::MaterialShaderDesc& shader,
                                                                    CookReport& report);
};

} // namespace reality::cooker
