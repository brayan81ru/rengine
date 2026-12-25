#pragma once

#include <RealityAssetMeta/Material/MaterialDescription.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Material/MaterialTextureUsage.h>

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reality::core
{
class MaterialShaderRegistry;
struct MaterialShaderDesc;
}

namespace reality::assetmeta
{

struct MaterialSource;

// Turns a source into what its .rmat says. The only place with these rules: the cooker writes the result and the editor
// previews it, so both agree.
//
// Stateless. Threads: safe from any thread; findTexture is called in the one of the caller.
class MaterialResolver
{
public:
    MaterialResolver() = delete;

    // The cooked texture of a path of the source for a use. Empty, and it is an error of the material, if there is none.
    using FindTexture = std::function<std::optional<core::AssetId>(std::string_view path, core::MaterialTextureUsage usage)>;

    // Of an instance.
    struct Parent
    {
        core::AssetId m_id{};
        const MaterialDescription* m_description = nullptr; // Not null (asserted). A master, or an instance already resolved.
    };

    // The names, types and limits are checked against the shader. parent: empty in a master (asserted). An instance of an
    // instance takes the values of its parent below its own, and names the master of it: chains are flattened one step at a
    // time, and finding the parents, or a cycle, is for the caller.
    //
    // Empty, with every reason added to errors, if something does not match.
    static std::optional<MaterialDescription> Resolve(const MaterialSource& source, const std::optional<Parent>& parent,
                                                      const core::MaterialShaderRegistry& shaders,
                                                      const FindTexture& findTexture, std::vector<std::string>& errors);

    // The same with the description of a shader that is not in the registry, as that of a graph. source.m_shader is not
    // read. Whether the base of the shader can blend is not checked: it is for the caller (MaterialGraphCompiler does).
    static std::optional<MaterialDescription> Resolve(const MaterialSource& source, const std::optional<Parent>& parent,
                                                      const core::MaterialShaderDesc& shader,
                                                      const FindTexture& findTexture, std::vector<std::string>& errors);
};

} // namespace reality::assetmeta
