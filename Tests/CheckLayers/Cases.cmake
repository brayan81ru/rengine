# Cases for RunCase.cmake. Each one declares a tiny tree and the messages expected.
# Add the name to REALITY_LAYER_CASES so that ctest runs it.
set(case_found TRUE)

# --- Accepted ----------------------------------------------------------------
if(CASE STREQUAL "allowed_dependencies")
    source(Source/RealityRHI/Public/RealityRHI/Device.h "#include <RealityCore/Core.h>")
    source(Source/RealityRHI/Private/Device.cpp [[
#include "RealityRHI/Device.h"
#include "../Public/RealityRHI/Device.h"
#include <vector>]])
    source(Source/RealityEngine/Private/World.cpp "#include <entt/entt.hpp>")
    source(Source/RealityEngine/Private/Tools.cpp "#include <imgui.h>")
    source(Apps/Sandbox/Private/Panel.cpp "#include <imgui.h>")
    source(Source/RealityEditorUI/Public/RealityEditorUI/Theme.h "#include <imgui.h>")
    source(Source/RealityEditor/Private/Inspector.cpp [[
#include <imgui.h>
#include <RealityEditorUI/Theme.h>
#include <RealityEngine/World.h>]])
    source(Apps/Editor/Private/Main.cpp [[
#include <imgui.h>
#include <RealityEditor/Inspector.h>]])
    source(Source/RealityRenderer/Private/Layout.cpp "#include <ShaderLayouts/ImGui/ImGui.h>")
    source(Tools/AssetCooker/Private/Import.cpp [[
#include <assimp/Importer.hpp>
#include <dxc/dxcapi.h>
#include <mikktspace.h>]])
    source(Apps/Sandbox/Private/Main.cpp [[
#include <RealityEngine/World.h>
#include <RealityRHI/Device.h>]])
    links(Sandbox RealityCore RealityRHI RealityEngine)
    links(RealityRHI RealityCore nvrhi)
    links(AssetCooker RealityCore RealityAssetMeta assimp::assimp)
    links(RealityAssetMeta RealityCore rapidjson)
    links(RealityEditorUI RealityCore imgui::imgui)
    links(RealityEditor RealityEngine RealityEditorUI)
    links(Editor RealityEditor RealityEditorUI RealityEngine)

elseif(CASE STREQUAL "commented_includes")
    source(Source/RealityCore/Private/Core.cpp [=[
// #include <RealityRHI/Device.h>
/* #include <assimp/scene.h> */
/*
#include <entt/entt.hpp>
*/
// continued comment \
#include <RealityEngine/World.h>
const char* kText = R"x(
#include <RealityRenderer/Pass.h>
)x";
const char* kUrl = "#include <assimp/scene.h>";]=])

elseif(CASE STREQUAL "third_party_ignored")
    source(third_party/lib/bad.h "#include <RealityEngine/World.h>")
    source(Source/RealityCore/Private/Core.cpp "#include <nvrhi/nvrhi.h>")

# --- Upward and forbidden includes -------------------------------------------
elseif(CASE STREQUAL "upward_include_angle")
    source(Source/RealityCore/Private/Core.cpp "#include <RealityRHI/Device.h>")
    set(expected "RealityCore must not include RealityRHI")

elseif(CASE STREQUAL "upward_include_quote")
    source(Source/RealityRenderCore/Private/Graph.cpp "#include \"RealityRenderer/Pass.h\"")
    set(expected "RealityRenderCore must not include RealityRenderer")

elseif(CASE STREQUAL "sibling_include")
    source(Source/RealityPhysics/Private/World.cpp "#include <RealityAudio/Mixer.h>")
    set(expected "RealityPhysics must not include RealityAudio")

elseif(CASE STREQUAL "relative_include")
    source(Source/RealityRHI/Private/Secret.h "#pragma once")
    source(Source/RealityCore/Private/Core.cpp "#include \"../../RealityRHI/Private/Secret.h\"")
    set(expected "RealityCore must not include RealityRHI")

elseif(CASE STREQUAL "relative_include_backslash")
    source(Source/RealityCore/Private/Core.cpp [[#include "..\..\RealityRHI\Private\Missing.h"]])
    set(expected "RealityCore must not include RealityRHI")

elseif(CASE STREQUAL "unprefixed_private_header")
    source(Tools/AssetCooker/Private/MeshImporter.h "#pragma once")
    source(Source/RealityEngine/Private/World.cpp "#include \"MeshImporter.h\"")
    set(expected "RealityEngine must not include AssetCooker")

elseif(CASE STREQUAL "disguised_include")
    # BOM, spacing, a comment before the directive and code full of list metacharacters.
    string(ASCII 239 187 191 bom)
    source(Source/RealityCore/Private/Bom.cpp "${bom}#include <RealityAI/Agent.h>")
    source(Source/RealityCore/Private/Spaced.cpp [=[
int a[2] = {1'000, 2}; const char* s = "/*"; char q = '"';
/* why */  #  include   <RealityAudio/Mixer.h> // trailing]=])
    set(expected
        "RealityCore must not include RealityAI"
        "RealityCore must not include RealityAudio")

elseif(CASE STREQUAL "tests_follow_module_rules")
    source(Tests/RealityCore/CoreTest.cpp "#include <RealityEngine/World.h>")
    set(expected "RealityCore must not include RealityEngine")

elseif(CASE STREQUAL "unknown_module")
    source(Source/RealityUndeclared/Private/Thing.cpp "int x;")
    set(expected "not inside a module declared")

# --- Modules never depend on applications -------------------------------------
elseif(CASE STREQUAL "module_includes_app")
    source(Source/RealityEngine/Private/World.cpp "#include <Sandbox/Demo.h>")
    set(expected "RealityEngine must not include Sandbox")

elseif(CASE STREQUAL "module_includes_app_header")
    source(Apps/Sandbox/Private/Demo.h "#pragma once")
    source(Source/RealityCore/Private/Core.cpp "#include \"Demo.h\"")
    set(expected "RealityCore must not include Sandbox")

elseif(CASE STREQUAL "module_links_app")
    links(RealityEngine Sandbox)
    set(expected "RealityEngine must not link Sandbox")

# --- The runtime never depends on the editor ----------------------------------
elseif(CASE STREQUAL "runtime_includes_editor_ui")
    source(Source/RealityEngine/Private/World.cpp "#include <RealityEditorUI/Theme/EditorTheme.h>")
    set(expected "RealityEngine must not include RealityEditorUI")

elseif(CASE STREQUAL "runtime_includes_editor")
    source(Source/RealityRenderer/Private/Pass.cpp "#include <RealityEditor/Selection.h>")
    set(expected "RealityRenderer must not include RealityEditor")

elseif(CASE STREQUAL "runtime_includes_editor_app")
    source(Apps/Editor/Private/EditorApplication.h "#pragma once")
    source(Source/RealityEngine/Private/World.cpp "#include \"EditorApplication.h\"")
    set(expected "RealityEngine must not include Editor")

elseif(CASE STREQUAL "runtime_links_editor_ui")
    links(RealityCore RealityEditorUI)
    set(expected "RealityCore must not link RealityEditorUI")

elseif(CASE STREQUAL "runtime_links_editor")
    links(RealityEngine "$<$<CONFIG:Debug>:RealityEditor>")
    set(expected "RealityEngine must not link RealityEditor")

elseif(CASE STREQUAL "runtime_links_editor_app")
    links(RealityEngine Editor)
    set(expected "RealityEngine must not link Editor")

elseif(CASE STREQUAL "editor_ui_includes_engine")
    source(Source/RealityEditorUI/Private/Widget.cpp "#include <RealityEngine/World.h>")
    set(expected "RealityEditorUI must not include RealityEngine")

elseif(CASE STREQUAL "editor_includes_entt")
    source(Source/RealityEditor/Private/Selection.cpp "#include <entt/entt.hpp>")
    set(expected "RealityEditor must not include entt")

elseif(CASE STREQUAL "sandbox_links_editor")
    links(Sandbox RealityEditor)
    set(expected "Sandbox must not link RealityEditor")

# --- Asset metadata is for the tools only -------------------------------------
elseif(CASE STREQUAL "runtime_includes_asset_meta")
    source(Source/RealityEngine/Private/World.cpp "#include <RealityAssetMeta/AssetMeta.h>")
    set(expected "RealityEngine must not include RealityAssetMeta")

elseif(CASE STREQUAL "runtime_links_asset_meta")
    links(RealityCore RealityAssetMeta)
    set(expected "RealityCore must not link RealityAssetMeta")

elseif(CASE STREQUAL "sandbox_includes_asset_meta")
    source(Apps/Sandbox/Private/Main.cpp "#include <RealityAssetMeta/AssetMetaFile.h>")
    set(expected "Sandbox must not include RealityAssetMeta")

elseif(CASE STREQUAL "sandbox_links_asset_meta")
    links(Sandbox RealityAssetMeta)
    set(expected "Sandbox must not link RealityAssetMeta")

# --- Restricted libraries ----------------------------------------------------
elseif(CASE STREQUAL "runtime_includes_assimp")
    source(Source/RealityEngine/Private/World.cpp "#include <assimp/scene.h>")
    set(expected "RealityEngine must not include assimp")

elseif(CASE STREQUAL "runtime_includes_dxc")
    source(Source/RealityRenderCore/Private/Shader.cpp "#include <dxc/dxcapi.h>")
    set(expected "RealityRenderCore must not include dxc")

elseif(CASE STREQUAL "runtime_includes_msdfgen")
    source(Source/RealityRenderer/Private/Text.cpp "#include <msdfgen.h>")
    set(expected "RealityRenderer must not include msdfgen")
elseif(CASE STREQUAL "runtime_includes_mikktspace")
    source(Source/RealityRenderer/Private/Mesh.cpp "#include \"mikktspace.h\"")
    set(expected "RealityRenderer must not include mikktspace")

elseif(CASE STREQUAL "runtime_includes_cooker")
    source(Source/RealityEngine/Private/World.cpp "#include <AssetCooker/Cooker.h>")
    set(expected "RealityEngine must not include AssetCooker")

elseif(CASE STREQUAL "renderer_includes_entt")
    source(Source/RealityRenderer/Private/Pass.cpp "#include <entt/entt.hpp>")
    set(expected "RealityRenderer must not include entt")

elseif(CASE STREQUAL "pragma_comment_lib")
    source(Source/RealityCore/Private/Core.cpp "#pragma comment(lib, \"assimp-vc143-mt.lib\")")
    set(expected "RealityCore must not link assimp")

elseif(CASE STREQUAL "renderer_includes_imgui")
    source(Source/RealityRenderer/Private/Overlay.cpp "#include <imgui.h>")
    set(expected "RealityRenderer must not include imgui")

elseif(CASE STREQUAL "renderer_links_imgui")
    links(RealityRenderer imgui::imgui)
    set(expected "RealityRenderer must not link imgui")

# --- Links -------------------------------------------------------------------
elseif(CASE STREQUAL "upward_link")
    links(RealityCore RealityRHI)
    set(expected "RealityCore must not link RealityRHI")

elseif(CASE STREQUAL "genex_link")
    links(RealityPhysics "$<LINK_ONLY:RealityEngine>")
    set(expected "RealityPhysics must not link RealityEngine")

elseif(CASE STREQUAL "runtime_links_assimp")
    links(RealityEngine "$<$<CONFIG:Debug>:assimp::assimp>")
    set(expected "RealityEngine must not link assimp")

elseif(CASE STREQUAL "runtime_links_dxc")
    links(RealityRenderCore Microsoft::DirectXShaderCompiler)
    set(expected "RealityRenderCore must not link dxc")

elseif(CASE STREQUAL "runtime_links_msdfgen")
    links(RealityRenderer msdfgen::msdfgen-core)
    set(expected "RealityRenderer must not link msdfgen")
elseif(CASE STREQUAL "runtime_links_mikktspace")
    links(RealityRenderer mikktspace::mikktspace)
    set(expected "RealityRenderer must not link mikktspace")

elseif(CASE STREQUAL "runtime_links_cooker")
    links(RealityEngine AssetCooker)
    set(expected "RealityEngine must not link AssetCooker")

elseif(CASE STREQUAL "runtime_links_shader_cooker")
    links(RealityRenderCore ShaderCookerLib)
    set(expected "RealityRenderCore must not link shadercooker")

elseif(CASE STREQUAL "renderer_links_entt")
    links(RealityRenderer EnTT::EnTT)
    set(expected "RealityRenderer must not link entt")

# --- Cycles ------------------------------------------------------------------
elseif(CASE STREQUAL "include_cycle")
    source(Source/RealityCore/Private/Core.cpp "#include <RealityRenderCore/Graph.h>")
    source(Source/RealityRHI/Private/Device.cpp "#include <RealityCore/Core.h>")
    source(Source/RealityRenderCore/Private/Graph.cpp "#include <RealityRHI/Device.h>")
    set(expected "cycle in the includes and links: RealityCore -> RealityRenderCore -> ")

elseif(CASE STREQUAL "table_cycle")
    source(layers.cmake [[
set(REALITY_MODULES RealityCore RealityRHI)
set(REALITY_DEPS_RealityCore RealityRHI)
set(REALITY_DEPS_RealityRHI RealityCore)]])
    list(APPEND extra_args "-DREALITY_LAYERS_FILE=${root}/layers.cmake")
    set(expected "cycle in the dependency table")

else()
    set(case_found FALSE)
endif()
