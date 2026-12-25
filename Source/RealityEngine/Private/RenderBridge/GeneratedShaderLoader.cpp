#include <RealityEngine/RenderBridge/GeneratedShaderLoader.h>

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <functional>
#include <optional>
#include <set>
#include <string_view>
#include <utility>

namespace reality::engine
{

std::vector<core::GeneratedMaterialShader> GeneratedShaderLoader::Load(
    core::AssetLoader& loader, std::span<const core::MaterialProgramRef> programs,
    const core::MaterialShaderRegistry& shaders, std::vector<std::string>& warnings)
{
    std::set<std::string_view, std::less<>> names;
    std::vector<core::AssetHandle<core::MaterialView>> handles;
    std::vector<std::string_view> asked; // Of each handle.
    for (const core::MaterialProgramRef& program : programs)
    {
        if (!core::GeneratedMaterialShader::IsGeneratedName(program.m_shader)
            || shaders.FindShader(program.m_shader) != nullptr || !names.insert(program.m_shader).second)
        {
            continue;
        }
        // All asked before waiting, so that the workers read them at once.
        handles.push_back(loader.Load<core::MaterialView>(core::AssetId::FromPath(program.m_shader)));
        asked.push_back(program.m_shader);
    }

    std::vector<core::GeneratedMaterialShader> result;
    for (std::size_t i = 0; i < handles.size(); ++i)
    {
        loader.Wait(handles[i]);
        const core::MaterialView* const material = handles[i].Get();
        std::string reason = "it could not be loaded";
        std::optional<core::GeneratedMaterialShader> shader;
        if (material != nullptr)
        {
            shader = core::GeneratedMaterialShader::Read(*material, shaders, reason);
        }
        // A .rmat that was copied under another name would not be the one of the list.
        if (shader && shader->m_desc->m_name != asked[i])
        {
            shader.reset();
            reason = "it has another name";
        }
        if (shader)
        {
            result.push_back(std::move(*shader));
        }
        else
        {
            warnings.push_back("The pipelines of " + std::string(asked[i]) + " are not prepared: " + reason);
        }
    }
    return result;
}

} // namespace reality::engine
