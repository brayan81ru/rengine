#pragma once

#include <RealityCore/Material/MaterialShaderDesc.h>
#include <RealityCore/Material/ShaderBaseDesc.h>

#include <memory>
#include <string_view>
#include <vector>

namespace reality::core
{

// The shader bases and the material shaders that exist, by name. Adding one here, with its HLSL in the build, is all
// that a new shader needs: the renderer, the cooker and the editor go through this registry and name none.
//
//   MaterialShaderRegistry registry;
//   CoreMaterialShaders::Register(registry);
//   registry.AddShaderBase(MakeMyBase());   // Of the game or of a test.
//   registry.AddShader(MakeMyShader());
//   registry.Freeze();
//   SceneRenderer::Create(..., registry, ...);
//
// Two phases, as NodeGraphSchema: registration, and read-only use after Freeze. The shaders that graphs generate are not
// added here, because they come and go with their assets: each .rmat describes its own (Ticket 8.3).
//
// It is in RealityCore because the cooker needs the surface of a base to compile a graph, and does not see the renderer.
//
// Ownership: owns the descriptions, which never move. The application owns the registry; there is no global instance.
// Lifetime: must outlive the SceneRenderer.
// Threads: one thread until Freeze; then every const function is safe from any thread, without locks.
class MaterialShaderRegistry
{
public:
    MaterialShaderRegistry();
    ~MaterialShaderRegistry();

    MaterialShaderRegistry(const MaterialShaderRegistry&) = delete;
    MaterialShaderRegistry& operator=(const MaterialShaderRegistry&) = delete;

    // Both assert and return false, without registering anything, if the registry is frozen or the description breaks a
    // rule stated in its structs. The files are not looked for here.

    // Also false without ShaderBaseDesc::kOpacityField.
    bool AddShaderBase(ShaderBaseDesc desc);

    // Its base must be registered already.
    bool AddShader(MaterialShaderDesc desc);

    // The rules of AddShader without adding it, for a description read from a file, which may be wrong. Needs no Freeze.
    bool IsValid(const MaterialShaderDesc& desc) const;

    void Freeze() noexcept;
    bool IsFrozen() const noexcept;

    // nullptr if not registered.
    const ShaderBaseDesc* FindShaderBase(std::string_view name) const noexcept;
    const MaterialShaderDesc* FindShader(std::string_view name) const noexcept;

    // In registration order.
    std::vector<const ShaderBaseDesc*> GetShaderBases() const;
    std::vector<const MaterialShaderDesc*> GetShaders() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace reality::core
