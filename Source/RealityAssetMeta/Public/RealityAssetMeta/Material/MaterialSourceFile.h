#pragma once

#include <RealityAssetMeta/Material/MaterialSource.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::assetmeta
{

// The text of a .rmaterial and of a .rmatinst. As AssetMetaFile, it does not touch the disk.
//
// Stateless. Threads: safe from any thread.
class MaterialSourceFile
{
public:
    MaterialSourceFile() = delete;

    static constexpr std::string_view kMasterExtension = ".rmaterial";
    static constexpr std::string_view kInstanceExtension = ".rmatinst";

    // The text is untrusted. Empty, with the reasons added to errors, if it is not strict JSON, has an unknown or repeated
    // key, or a value of the wrong kind. What depends on the shader or on other files is for MaterialResolver.
    static std::optional<MaterialSource> Read(std::string_view text, bool isInstance, std::vector<std::string>& errors);

    // Always the same text for the same content: order of docs/formats/rmaterial.md, the lists in the order that they have,
    // four spaces, LF. Reading it gives an equal MaterialSource. The blend mode, the faces and the sampling are left out when
    // they have the default value; a parameter, a texture, an option or alphaCutoff, never.
    static std::string Write(const MaterialSource& source);
};

} // namespace reality::assetmeta
