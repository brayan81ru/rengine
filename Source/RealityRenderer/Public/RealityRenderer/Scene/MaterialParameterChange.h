#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/MaterialParameterType.h>

#include <array>
#include <string>

namespace reality::renderer
{

// A new value for a parameter of a material that is loaded, a master or an instance. See SceneAssetUpdates.
//
// The value lasts until the next change, or until the material is released: if it is loaded again, it has the values of
// its file. The instances of a master follow it, except those whose file gives that parameter or that have changed it.
struct MaterialParameterChange
{
    core::AssetId material;
    std::string name; // core::MaterialParameterDesc::m_name.
    core::MaterialParameterType type = core::MaterialParameterType::Float;
    std::array<float, 4> value{}; // Finite. Those beyond the type are ignored.
    bool isReset = false; // Back to the value of the file, or of the master if the file does not give it. No value.
};

} // namespace reality::renderer
