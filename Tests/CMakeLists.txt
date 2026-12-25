# Layer checks need only CMake, so they run in every preset, Shipping included.
set(layer_work_dir "${CMAKE_CURRENT_BINARY_DIR}/CheckLayers")

add_test(NAME Layers.Project
    COMMAND "${CMAKE_COMMAND}"
        "-DREALITY_ROOT=${PROJECT_SOURCE_DIR}"
        "-DREALITY_LINK_GRAPH=${PROJECT_BINARY_DIR}/RealityLinkGraph.cmake"
        -P "${PROJECT_SOURCE_DIR}/cmake/CheckLayers.cmake"
)

set(REALITY_LAYER_CASES
    allowed_dependencies commented_includes third_party_ignored
    upward_include_angle upward_include_quote sibling_include
    relative_include relative_include_backslash unprefixed_private_header
    disguised_include tests_follow_module_rules unknown_module
    runtime_includes_assimp runtime_includes_dxc runtime_includes_mikktspace
    runtime_includes_cooker renderer_includes_entt pragma_comment_lib
    runtime_includes_msdfgen runtime_links_msdfgen
    runtime_links_shader_cooker
    upward_link genex_link runtime_links_assimp runtime_links_dxc
    runtime_links_mikktspace runtime_links_cooker renderer_links_entt
    include_cycle table_cycle
    renderer_includes_imgui renderer_links_imgui
    module_includes_app module_includes_app_header module_links_app
    runtime_includes_editor_ui runtime_includes_editor runtime_includes_editor_app
    runtime_links_editor_ui runtime_links_editor runtime_links_editor_app
    editor_ui_includes_engine editor_includes_entt sandbox_links_editor
    runtime_includes_asset_meta runtime_links_asset_meta sandbox_includes_asset_meta sandbox_links_asset_meta
)
foreach(case IN LISTS REALITY_LAYER_CASES)
    add_test(NAME Layers.Case.${case}
        COMMAND "${CMAKE_COMMAND}"
            "-DCASE=${case}"
            "-DCHECK_SCRIPT=${PROJECT_SOURCE_DIR}/cmake/CheckLayers.cmake"
            "-DWORK_DIR=${layer_work_dir}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckLayers/RunCase.cmake"
    )
endforeach()

add_test(NAME Layers.LinkGraph
    COMMAND "${CMAKE_COMMAND}"
        "-DREALITY_CMAKE_DIR=${PROJECT_SOURCE_DIR}/cmake"
        "-DWORK_DIR=${layer_work_dir}"
        "-DGENERATOR=${CMAKE_GENERATOR}"
        "-DGENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/CheckLayers/RunLinkGraph.cmake"
)

# SPIR-V validation needs no GPU, so it also runs in every preset.
get_property(shader_outputs GLOBAL PROPERTY REALITY_SHADER_OUTPUTS)
foreach(output IN LISTS shader_outputs)
    file(RELATIVE_PATH name "${REALITY_SHADER_OUTPUT_DIR}" "${output}")
    add_test(NAME Shaders.SpirvVal.${name}
        COMMAND "${REALITY_SPIRV_VAL}" --target-env ${REALITY_SHADER_TARGET_ENV} "${name}"
        # spirv-val cannot open paths outside the code page of Windows: relative to the build.
        WORKING_DIRECTORY "${REALITY_SHADER_OUTPUT_DIR}")
endforeach()

# The shader rules: an incoherent layout or a changed include, in a throwaway project that really builds. It
# needs no GPU either.
add_test(NAME Shaders.Build
    COMMAND "${CMAKE_COMMAND}"
        "-DREALITY_CMAKE_DIR=${PROJECT_SOURCE_DIR}/cmake"
        "-DREALITY_SHADER_COOKER=$<TARGET_FILE:ShaderCooker>"
        "-DREALITY_DXC=${REALITY_DXC}"
        "-DREALITY_SPIRV_VAL=${REALITY_SPIRV_VAL}"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/ShaderBuild"
        "-DGENERATOR=${CMAKE_GENERATOR}"
        "-DGENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
        "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/ShaderBuild/RunShaderBuild.cmake"
)

# The sample project still cooks everything that the applications cooked before it was one. Needs no GPU: it reads the
# index of the cook of the build.
if(TARGET SandboxCook)
    get_property(sandbox_index GLOBAL PROPERTY REALITY_PROJECT_Sandbox_INDEX)
    add_test(NAME Projects.Ids
        COMMAND "${CMAKE_COMMAND}"
            "-DINDEX=${sandbox_index}"
            "-DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/Projects/SandboxCookedPaths.txt"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/Projects/CheckCookedPaths.cmake"
    )
endif()

# Each template of the Project Hub cooks cleanly and has its startup scene. Needs no GPU.
if(TARGET AssetCookerCli)
    foreach(template IN ITEMS Empty Scene3D)
        add_test(NAME Projects.Template.${template}
            COMMAND "${CMAKE_COMMAND}"
                "-DCOOKER=$<TARGET_FILE:AssetCookerCli>"
                "-DTEMPLATE=${PROJECT_SOURCE_DIR}/Templates/${template}"
                "-DLIBRARY=${CMAKE_CURRENT_BINARY_DIR}/Templates/${template}/Library"
                "-DPLATFORM=${REALITY_HOST_PLATFORM}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/Projects/CheckTemplate.cmake"
        )
    endforeach()
endif()

# The deployed game for a few frames with synchronization validation, with the sample project in Game/; skipped without a
# window system or a GPU.
if(REALITY_BUILD_TESTS AND TARGET SandboxCook)
    add_test(NAME Player.Smoke
        COMMAND Player --cvar sys.Player.ExitAfterFrames=120 --cvar r.Device.Validation=2
            --cvar sys.Player.RequireScene=true)
    set_tests_properties(Player.Smoke PROPERTIES SKIP_RETURN_CODE 77 RUN_SERIAL TRUE TIMEOUT 120)
    # No frame after the loading screen may hitch. Without validation, which changes the times.
    foreach(scene IN ITEMS Showcase Village)
        add_test(NAME Player.LoadFrames.${scene}
            COMMAND Player --cvar sys.Player.ExitAfterFrames=90 --cvar sys.Player.RequireScene=true
                --cvar sys.Project.StartupScene=Scenes/${scene}.rscene
                --cvar sys.Loading.MaxFrameMilliseconds=200)
        set_tests_properties(Player.LoadFrames.${scene} PROPERTIES SKIP_RETURN_CODE 77 RUN_SERIAL TRUE TIMEOUT 120)
    endforeach()
    # Shipping rejects the CVars that this one needs.
    if(NOT REALITY_SHIPPING)
        add_test(NAME Player.Pipelines
            COMMAND "${CMAKE_COMMAND}" "-DPLAYER=$<TARGET_FILE:Player>"
                "-DDIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/PlayerPipelines"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/Player/CheckPipelines.cmake")
        set_tests_properties(Player.Pipelines PROPERTIES RUN_SERIAL TRUE TIMEOUT 600
            SKIP_REGULAR_EXPRESSION "No window system or GPU: skipped")
    endif()
endif()

# A whole export with the Player package of the build, which only Shipping makes. Needs no GPU except to run the game.
if(REALITY_SHIPPING AND TARGET AssetCookerCli)
    set(export_profile_windows Windows)
    set(export_profile_linux Linux)
    set(export_profile_macos macOS)
    add_test(NAME Player.Export
        COMMAND "${CMAKE_COMMAND}"
            "-DCOOKER=$<TARGET_FILE:AssetCookerCli>"
            "-DPROJECT=${PROJECT_SOURCE_DIR}/Projects/Sandbox"
            "-DPACKAGE=${PROJECT_BINARY_DIR}/PlayerPackage"
            "-DPLATFORM=${REALITY_HOST_PLATFORM}"
            "-DPROFILE=${export_profile_${REALITY_HOST_PLATFORM}}"
            "-DDIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/PlayerExport"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/Player/CheckExport.cmake")
    set_tests_properties(Player.Export PROPERTIES RUN_SERIAL TRUE TIMEOUT 900
        SKIP_REGULAR_EXPRESSION "No Player package: skipped")
endif()

# Unit tests (doctest) are development only.
if(REALITY_BUILD_TESTS AND NOT REALITY_SHIPPING)
    find_package(doctest CONFIG REQUIRED)

    # reality_add_test(<Module> <sources...>): one doctest executable linked to <Module>.
    function(reality_add_test module)
        set(target ${module}Tests)
        add_executable(${target} "${PROJECT_SOURCE_DIR}/Tests/TestMain.cpp" ${ARGN})
        target_compile_features(${target} PRIVATE cxx_std_20)
        reality_target_defaults(${target})
        target_link_libraries(${target} PRIVATE ${module} doctest::doctest)
        add_test(NAME ${module}.Unit COMMAND ${target})
    endfunction()

    add_subdirectory(RealityCore)
    add_subdirectory(RealityRHI)
    add_subdirectory(RealityRenderCore)
    add_subdirectory(RealityRenderer)
    add_subdirectory(RealityEngine)
    if(REALITY_BUILD_EDITOR)
        add_subdirectory(RealityEditorUI)
        add_subdirectory(RealityEditor)
    endif()
    if(REALITY_BUILD_COOKER)
        add_subdirectory(RealityAssetMeta)
        add_subdirectory(AssetCooker)
    endif()
    add_subdirectory(Sandbox)
endif()
