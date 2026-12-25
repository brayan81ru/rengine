#pragma once

#include <RealityCore/NodeGraph/INodeEmitter.h>
#include <RealityCore/NodeGraph/NodeGraphSchema.h>
#include <RealityCore/NodeGraph/NodeImplementationRegistry.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace reality::core
{
class MaterialShaderRegistry;
struct NodeType;
} // namespace reality::core

namespace reality::assetmeta
{

// The nodes that a material graph may have, with the HLSL that each one writes. The list is in
// docs/architecture/material-graph.md. A node exists only if core::MaterialShaderDesc can do it: what a material receives
// is MaterialInput.hlsli, and what it gives is the surface of its base.
//
// For each shader base of the registry there is an output node, "Output.Core_PBR", with one input for each of its
// core::SurfaceFieldDesc, in their order and with their default value. So a new base needs nothing here.
//
// Ownership: the cooker, the editor. It outlives every graph that uses its schema, and the registry outlives it.
// Threads: immutable: safe from any thread.
class MaterialNodeLibrary
{
public:
    // Of the pin types of the schema. Between numbers there are conversions, as in the page above; none for the textures.
    static constexpr std::string_view kFloat = "Float";
    static constexpr std::string_view kFloat2 = "Float2";
    static constexpr std::string_view kFloat3 = "Float3";
    static constexpr std::string_view kFloat4 = "Float4";
    static constexpr std::string_view kTexture = "Texture"; // Without constants: it has to be connected.
    static constexpr std::string_view kNormalTexture = "NormalTexture"; // Only for the nodes that decode normals.

    static constexpr std::string_view kOutputPrefix = "Output.";

    // Property of the nodes "Parameter.*" and "Texture.*": the name of one of the lists of MaterialGraphSource.
    static constexpr std::string_view kNameProperty = "Name";

    explicit MaterialNodeLibrary(const core::MaterialShaderRegistry& shaders); // Frozen (asserted).
    ~MaterialNodeLibrary();

    MaterialNodeLibrary(const MaterialNodeLibrary&) = delete;
    MaterialNodeLibrary& operator=(const MaterialNodeLibrary&) = delete;

    const core::NodeGraphSchema& GetSchema() const noexcept; // Frozen.
    const core::NodeImplementationRegistry<core::INodeEmitter>& GetEmitters() const noexcept; // Complete.

    static std::string GetOutputNode(std::string_view shaderBase); // The name of its node type.
    static std::optional<std::string_view> GetShaderBase(const core::NodeType& node) noexcept; // Empty: not an output.

    // Whether the node type reads the lists of parameters or of textures by kNameProperty.
    static bool IsParameter(const core::NodeType& node) noexcept;
    static bool IsTexture(const core::NodeType& node) noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::assetmeta
