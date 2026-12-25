# The editor (docs/roadmap/MASTER_PLAN.md, phase E). Only outside of Shipping (REALITY_BUILD_EDITOR), and no module
# may depend on it (cmake/RealityLayers.cmake).
add_executable(Editor
    Private/Main.cpp
    Private/BrandingAssets.cpp
    Private/SplashScreen.cpp
    Private/EditorApplication.cpp
    Private/EditorImport.cpp
    Private/EditorFrameRenderer.cpp
    Private/EditorGraphics.cpp
    Private/EditorPaths.cpp
    Private/EditorRenderer.cpp
    Private/EditorShaders.cpp
    Private/WindowScreenshot.cpp
)
target_include_directories(Editor PRIVATE Private)
target_compile_definitions(Editor PRIVATE REALITY_EDITOR_VERSION="${PROJECT_VERSION}")
# As AssetCooker names the platforms.
if(WIN32)
    set(editor_platform windows)
elseif(APPLE)
    set(editor_platform macos)
else()
    set(editor_platform linux)
endif()
target_compile_definitions(Editor PRIVATE REALITY_EDITOR_PLATFORM="${editor_platform}"
    REALITY_EDITOR_COOKER="${CMAKE_EXECUTABLE_PREFIX}AssetCooker${CMAKE_EXECUTABLE_SUFFIX}")
if(WIN32)
    target_sources(Editor PRIVATE Resources/Editor.rc) # The icon of the executable and of its window.
endif()
target_compile_features(Editor PRIVATE cxx_std_20)
reality_target_defaults(Editor)
reality_link_layers(Editor)
# The files read at run time go next to the executable, so that it finds them without paths of the build
# machine. A target of its own, so that a change of a shader or an .ini is copied without relinking.
add_custom_target(EditorData
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "$<TARGET_FILE_DIR:Editor>/Shaders" "$<TARGET_FILE_DIR:Editor>/Config"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Core_PBR" "$<TARGET_FILE_DIR:Editor>/Shaders/Core_PBR"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Core_UI" "$<TARGET_FILE_DIR:Editor>/Shaders/Core_UI"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Culling" "$<TARGET_FILE_DIR:Editor>/Shaders/Culling"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Environment" "$<TARGET_FILE_DIR:Editor>/Shaders/Environment"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/ForwardPlus" "$<TARGET_FILE_DIR:Editor>/Shaders/ForwardPlus"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/GBuffer" "$<TARGET_FILE_DIR:Editor>/Shaders/GBuffer"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Gizmos" "$<TARGET_FILE_DIR:Editor>/Shaders/Gizmos"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/HZB" "$<TARGET_FILE_DIR:Editor>/Shaders/HZB"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/ImGui" "$<TARGET_FILE_DIR:Editor>/Shaders/ImGui"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Lighting" "$<TARGET_FILE_DIR:Editor>/Shaders/Lighting"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Material" "$<TARGET_FILE_DIR:Editor>/Shaders/Material"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Meshlets" "$<TARGET_FILE_DIR:Editor>/Shaders/Meshlets"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Outline" "$<TARGET_FILE_DIR:Editor>/Shaders/Outline"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/RayTracing" "$<TARGET_FILE_DIR:Editor>/Shaders/RayTracing"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Shadows" "$<TARGET_FILE_DIR:Editor>/Shaders/Shadows"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Tonemap" "$<TARGET_FILE_DIR:Editor>/Shaders/Tonemap"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${PROJECT_SOURCE_DIR}/Config/Engine.ini"
        "${PROJECT_SOURCE_DIR}/Config/Scalability.ini"
        "$<TARGET_FILE_DIR:Editor>/Config"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/Scenes" "$<TARGET_FILE_DIR:Editor>/Scenes"
    VERBATIM
)
add_dependencies(EditorData RealityShaders)

# The assets of the editor are, for now, those of Sandbox and the meshes of the menu "Create" (Assets/, see
# Scripts/generate_primitives.py), cooked together into Assets/ next to the executable: there is one manifest. Without the
# cooker (REALITY_BUILD_COOKER=OFF) the editor runs without a scene and says so.
if(TARGET AssetCookerCli)
    # The editor imports and cooks with the cooker next to it, for its own platform, as the build does here.
    add_custom_target(EditorCooker
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:AssetCookerCli>" "$<TARGET_FILE_DIR:Editor>"
        VERBATIM
    )
    add_dependencies(EditorCooker AssetCookerCli)
    add_dependencies(EditorData EditorCooker)

    set(sandbox_dir "${PROJECT_SOURCE_DIR}/Apps/Sandbox/Assets")
    set(editor_dir "${CMAKE_CURRENT_SOURCE_DIR}/Assets")
    set(source_dir "${CMAKE_CURRENT_BINARY_DIR}/SourceAssets") # Both, merged.
    set(cooked_dir "${CMAKE_CURRENT_BINARY_DIR}/CookedAssets")
    set(manifest "${cooked_dir}/Assets.rmanifest")
    set(index "${CMAKE_CURRENT_BINARY_DIR}/AssetIndex.json") # Which source gave each asset, for the content browser.
    file(GLOB_RECURSE assets CONFIGURE_DEPENDS "${sandbox_dir}/*" "${editor_dir}/*")
    # Only rewritten when the list changes, so that removing a source cooks again too.
    set(asset_list "${CMAKE_CURRENT_BINARY_DIR}/EditorAssets.txt")
    file(CONFIGURE OUTPUT "${asset_list}" CONTENT "${assets}\n")
    add_custom_command(
        OUTPUT "${manifest}" "${index}"
        # The cooker leaves the files of previous runs.
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${cooked_dir}" "${source_dir}"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${sandbox_dir}" "${source_dir}"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${editor_dir}" "${source_dir}"
        COMMAND AssetCookerCli --source "${source_dir}" --output "${cooked_dir}" --index "${index}"
            --platform ${editor_platform}
        DEPENDS ${assets} "${asset_list}" AssetCookerCli
        COMMENT "Cooking the assets of the editor"
        VERBATIM
    )
    add_custom_target(EditorAssets
        COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${cooked_dir}" "$<TARGET_FILE_DIR:Editor>/Assets"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${index}" "$<TARGET_FILE_DIR:Editor>/AssetIndex.json"
        # Always, which keeps its time: the editor cooks again the sources that are newer than this file.
        COMMAND "${CMAKE_COMMAND}" -E copy "${manifest}" "$<TARGET_FILE_DIR:Editor>/Assets/Assets.rmanifest"
        DEPENDS "${manifest}" "${index}"
        VERBATIM
    )
    add_dependencies(EditorData EditorAssets)

    # The content browser shows and edits the sources where they are, not the merged copy that is cooked. The paths of this
    # machine stay in the build directory. The first directory receives the new assets.
    file(GENERATE OUTPUT "$<TARGET_FILE_DIR:Editor>/AssetSources.txt"
        CONTENT "|${sandbox_dir}\n|${editor_dir}\nScenes/|${CMAKE_CURRENT_SOURCE_DIR}/Scenes\n")
endif()
add_dependencies(Editor EditorData)

# The logos and the splash, cooked apart from the assets of the project into Branding/ next to the executable. The
# editor only reads DDS: it does not link a PNG decoder.
if(TARGET AssetCookerCli)
    set(source_dir "${CMAKE_CURRENT_SOURCE_DIR}/Branding")
    set(cooked_dir "${CMAKE_CURRENT_BINARY_DIR}/CookedBranding")
    set(manifest "${cooked_dir}/Assets.rmanifest")
    file(GLOB assets CONFIGURE_DEPENDS "${source_dir}/*.png" "${source_dir}/*.rmeta")
    add_custom_command(
        OUTPUT "${manifest}"
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${cooked_dir}"
        COMMAND AssetCookerCli --source "${source_dir}" --output "${cooked_dir}"
        DEPENDS ${assets} AssetCookerCli
        COMMENT "Cooking the branding of the editor"
        VERBATIM
    )
    add_custom_target(EditorBranding
        COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${cooked_dir}" "$<TARGET_FILE_DIR:Editor>/Branding"
        DEPENDS "${manifest}"
        VERBATIM
    )
    add_dependencies(EditorData EditorBranding)
endif()
