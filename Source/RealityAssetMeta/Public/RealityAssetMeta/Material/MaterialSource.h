#pragma once

#include <RealityAssetMeta/Material/MaterialSourceOption.h>
#include <RealityAssetMeta/Material/MaterialSourceParameter.h>
#include <RealityAssetMeta/Material/MaterialSourceTexture.h>
#include <RealityCore/Formats/MaterialBlendMode.h>

#include <optional>
#include <string>
#include <vector>

namespace reality::assetmeta
{

// The content of a .rmaterial (a master) or a .rmatinst (an instance), as it is written: only what the file says. See
// docs/formats/rmaterial.md. The cooker and the editor share it (Ticket E.19a); a game never has it.
//
// A value type, so a copy is what the undo or a comparison needs.
struct MaterialSource
{
    bool m_isInstance = false;
    std::string m_shader{}; // Of a master. Not empty.
    core::MaterialBlendMode m_blendMode = core::MaterialBlendMode::Opaque; // Of a master.
    bool m_twoSided = false; // Of a master.
    std::string m_parent{}; // Of an instance: the asset path of a .rmat. Not empty.
    std::optional<float> m_alphaCutoff{}; // Finite, not negative.
    std::vector<MaterialSourceOption> m_options{}; // Of a master. In the three lists, names are not repeated.
    std::vector<MaterialSourceParameter> m_parameters{};
    std::vector<MaterialSourceTexture> m_textures{};

    friend bool operator==(const MaterialSource&, const MaterialSource&) = default;
};

} // namespace reality::assetmeta
