# Single source of truth for the module layering described in CLAUDE.md.
# Used both to link the targets (reality_link_layers) and by CheckLayers.cmake.

# Ordered from the lowest layer to the highest.
set(REALITY_MODULES
    RealityCore
    RealityAssetMeta
    RealityRHI
    RealityRenderCore
    RealityRenderer
    RealityPhysics
    RealityAudio
    RealityAI
    RealityScripting
    RealityEngine
    RealityEditorUI
    RealityEditor
    AssetCooker
    Sandbox
    Editor
    Player
)

# Internal modules each module may include and link directly.
set(REALITY_DEPS_RealityCore "")
# Metadata of the assets, for the tools only: a game never reads it. No runtime list above may name it.
set(REALITY_DEPS_RealityAssetMeta RealityCore)
set(REALITY_DEPS_RealityRHI RealityCore)
set(REALITY_DEPS_RealityRenderCore RealityCore RealityRHI)
set(REALITY_DEPS_RealityRenderer RealityCore RealityRHI RealityRenderCore)
set(REALITY_DEPS_RealityPhysics RealityCore)
set(REALITY_DEPS_RealityAudio RealityCore)
set(REALITY_DEPS_RealityAI RealityCore)
set(REALITY_DEPS_RealityScripting RealityCore)
set(REALITY_DEPS_RealityEngine
    RealityCore
    RealityRHI
    RealityRenderCore
    RealityRenderer
    RealityPhysics
    RealityAudio
    RealityAI
    RealityScripting
)
# The editor, outside of Shipping (REALITY_BUILD_EDITOR). No runtime list above may name one of its modules.
set(REALITY_DEPS_RealityEditorUI RealityCore)
set(REALITY_DEPS_RealityEditor ${REALITY_DEPS_RealityEngine} RealityEngine RealityEditorUI RealityAssetMeta)
set(REALITY_DEPS_AssetCooker RealityCore RealityAssetMeta)
# Applications (Apps/) use the runtime modules. No list above may name one: the engine never depends on
# its applications.
set(REALITY_DEPS_Sandbox ${REALITY_DEPS_RealityEngine} RealityEngine)
set(REALITY_DEPS_Player ${REALITY_DEPS_RealityEngine} RealityEngine)
set(REALITY_DEPS_Editor ${REALITY_DEPS_RealityEditor} RealityEditor)

# Restricted third-party libraries. Only the modules in _MODULES may use them.
# _INCLUDE and _LINK are regular expressions matched against lower-cased names.
set(REALITY_RESTRICTED assimp dxc slang mikktspace meshoptimizer openexr libdeflate stb msdfgen shadercooker entt imgui)

set(REALITY_RESTRICTED_assimp_MODULES AssetCooker)
set(REALITY_RESTRICTED_assimp_INCLUDE "(^|/)assimp/")
set(REALITY_RESTRICTED_assimp_LINK "assimp")

set(REALITY_RESTRICTED_dxc_MODULES AssetCooker)
set(REALITY_RESTRICTED_dxc_INCLUDE "(^|/)dxc/|(^|/)dxc(api|isense)[.]h$")
set(REALITY_RESTRICTED_dxc_LINK "dxcompiler|directxshadercompiler|directx-dxc|(^|[^a-z])dxc([^a-z]|$)")

set(REALITY_RESTRICTED_slang_MODULES AssetCooker)
set(REALITY_RESTRICTED_slang_INCLUDE "(^|/)slang(/|(-[a-z-]+)?[.]h$)")
set(REALITY_RESTRICTED_slang_LINK "(^|[^a-z])slang([^a-z]|$)")

set(REALITY_RESTRICTED_mikktspace_MODULES AssetCooker)
set(REALITY_RESTRICTED_mikktspace_INCLUDE "mikktspace")
set(REALITY_RESTRICTED_mikktspace_LINK "mikktspace")

set(REALITY_RESTRICTED_meshoptimizer_MODULES AssetCooker)
set(REALITY_RESTRICTED_meshoptimizer_INCLUDE "meshoptimizer")
set(REALITY_RESTRICTED_meshoptimizer_LINK "meshoptimizer")

# Image decoding and compression of the cooker.
set(REALITY_RESTRICTED_openexr_MODULES AssetCooker)
set(REALITY_RESTRICTED_openexr_INCLUDE "(^|/)(openexr|imath)/|(^|/)imf[a-z0-9]+[.]h$")
set(REALITY_RESTRICTED_openexr_LINK "openexr|imath")

set(REALITY_RESTRICTED_libdeflate_MODULES AssetCooker)
set(REALITY_RESTRICTED_libdeflate_INCLUDE "(^|/)libdeflate[.]h$")
set(REALITY_RESTRICTED_libdeflate_LINK "libdeflate")

set(REALITY_RESTRICTED_stb_MODULES AssetCooker)
set(REALITY_RESTRICTED_stb_INCLUDE "(^|/)stb_[a-z0-9_]+[.]h$")
set(REALITY_RESTRICTED_stb_LINK "(^|[^a-z])stb([^a-z]|$)")

# Distance fields of the fonts.
set(REALITY_RESTRICTED_msdfgen_MODULES AssetCooker)
set(REALITY_RESTRICTED_msdfgen_INCLUDE "(^|/)msdfgen(/|(-[a-z-]+)?[.]h$)")
set(REALITY_RESTRICTED_msdfgen_LINK "msdfgen")

# The shader cooker, a build tool. Its headers are private, so an include of them is caught by the module rules.
set(REALITY_RESTRICTED_shadercooker_MODULES AssetCooker)
set(REALITY_RESTRICTED_shadercooker_INCLUDE "(^|/)shader/shader(cooker|compiler|layout)")
set(REALITY_RESTRICTED_shadercooker_LINK "shadercooker")

# The ECS belongs to RealityEngine: Renderer consumes proxies, the rest expose interfaces.
set(REALITY_RESTRICTED_entt_MODULES RealityEngine)
set(REALITY_RESTRICTED_entt_INCLUDE "(^|/)entt/|(^|/)entt[.]hpp$")
set(REALITY_RESTRICTED_entt_LINK "(^|[^a-z])entt([^a-z]|$)")

# Dear ImGui, for tools: RealityEngine owns its context, and the editor and the applications use it. The renderer
# draws a copy.
set(REALITY_RESTRICTED_imgui_MODULES RealityEngine RealityEditorUI RealityEditor Sandbox Editor)
# Anchored at the start: ShaderLayouts/ImGui/ImGui.h, generated from the shader of the renderer, is not it.
set(REALITY_RESTRICTED_imgui_INCLUDE "^(imgui/|backends/|misc/cpp/)?(imgui|imgui_internal|imgui_stdlib|imconfig|imstb_[a-z]+|imgui_impl_[a-z0-9_]+)[.]h$")
set(REALITY_RESTRICTED_imgui_LINK "(^|[^a-z])imgui([^a-z]|$)")
