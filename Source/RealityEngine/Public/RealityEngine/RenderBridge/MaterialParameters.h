#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/MaterialParameterType.h>
#include <RealityCore/Math/Glm.h>

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace reality::renderer
{
struct MaterialParameterChange;
}

namespace reality::engine
{

// Changes the parameters of the materials while the game runs, as in Unreal and Unity:
//
//   parameters.Set(core::AssetId::FromPath("Materials/Lamp.rmat"), "EmissiveFactor", glm::vec3(500.0f, 0.0f, 0.0f));
//
// A material is an asset, so everything that uses it changes. For only one object to change, give it an instance of its
// own. A change in a master is seen in its instances too, except in those that give that parameter or have changed it.
//
// Changes reach the renderer in the next SceneExtractor::Extract, with the proxy of the frame, and cost no pipeline.
// They do not load the material: those of one that is not loaded wait for it, and if it is released and loaded again
// they are applied again. They are not saved in the scene, and last until they are reset or this is destroyed.
//
// What a wrong name or type does is for the renderer, which knows the shader: it logs a warning and ignores it.
//
// Ownership: RenderAssets. Threads: the Game Thread.
class MaterialParameters
{
public:
    MaterialParameters();
    ~MaterialParameters();

    MaterialParameters(const MaterialParameters&) = delete;
    MaterialParameters& operator=(const MaterialParameters&) = delete;

    // material: not zero. name: not empty, see docs/formats/rmat.md for those of Core_PBR. value: finite, with the type of
    // the parameter; colors are linear. Otherwise it is asserted and ignored. The same value again costs nothing.
    void Set(core::AssetId material, std::string_view name, float value);
    void Set(core::AssetId material, std::string_view name, const glm::vec2& value);
    void Set(core::AssetId material, std::string_view name, const glm::vec3& value);
    void Set(core::AssetId material, std::string_view name, const glm::vec4& value);

    // Back to what the files say. Nothing happens if it was not set.
    void Reset(core::AssetId material, std::string_view name);
    void Reset(core::AssetId material); // All of them.

private:
    friend class AssetReplacement;
    friend class RenderAssets;

    enum class State : std::uint8_t
    {
        Sent,
        Set,
        Reset, // To be sent and forgotten.
    };

    struct Parameter
    {
        std::string name;
        core::MaterialParameterType type = core::MaterialParameterType::Float;
        std::array<float, 4> value{};
        State state = State::Set;
    };

    struct Material
    {
        std::vector<Parameter> parameters; // In the order of the first Set.
        bool isPending = false; // In m_pending.
    };

    void SetValue(core::AssetId material, std::string_view name, core::MaterialParameterType type,
                  const std::array<float, 4>& value);
    void MarkPending(core::AssetId id, Material& material);

    // The material has just been loaded: all that was set has to be sent.
    void Resend(core::AssetId material);

    // Adds what has changed since the last call. isLoaded: whether the renderer has a material, or gets it in this frame.
    void TakeChanges(const std::function<bool(core::AssetId)>& isLoaded,
                     std::vector<renderer::MaterialParameterChange>& changes);

    std::unordered_map<std::uint64_t, Material> m_materials; // By id. Only those with something set.
    std::vector<core::AssetId> m_pending; // In the order of the first change.
};

} // namespace reality::engine
