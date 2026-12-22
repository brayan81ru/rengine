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
    upward_link genex_link runtime_links_assimp runtime_links_dxc
    runtime_links_mikktspace runtime_links_cooker renderer_links_entt
    include_cycle table_cycle
    module_includes_app module_includes_app_header module_links_app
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
        COMMAND "${REALITY_SPIRV_VAL}" --target-env ${REALITY_SHADER_TARGET_ENV} "${output}")
endforeach()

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
    if(REALITY_BUILD_COOKER)
        add_subdirectory(AssetCooker)
    endif()
    add_subdirectory(Sandbox)
endif()
