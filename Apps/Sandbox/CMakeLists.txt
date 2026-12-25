# Incremental demo of the engine (docs/roadmap/MASTER_PLAN.md). Uses only the public API of the modules,
# and no module may depend on it (cmake/RealityLayers.cmake).
add_executable(Sandbox
    Private/AssetReport.cpp
    Private/AssetShowcase.cpp
    Private/Benchmark/BenchmarkRecorder.cpp
    Private/Benchmark/BenchmarkReport.cpp
    Private/Benchmark/BenchmarkRun.cpp
    Private/Benchmark/GpuBlockClassifier.cpp
    Private/Benchmark/SampleStatistics.cpp
    Private/ControlsHelp.cpp
    Private/DebugViewControl.cpp
    Private/FrameCapture.cpp
    Private/GraphicsContext.cpp
    Private/Main.cpp
    Private/NightSceneBuilder.cpp
    Private/Reference/VillageBuilder.cpp
    Private/Reference/VillageMotion.cpp
    Private/Reference/VillageRoute.cpp
    Private/SandboxApplication.cpp
    Private/SandboxController.cpp
    Private/SandboxFlashlight.cpp
    Private/SandboxFrameRenderer.cpp
    Private/SandboxGizmos.cpp
    Private/SandboxHud.cpp
    Private/SandboxLights.cpp
    Private/SandboxLog.cpp
    Private/SandboxMaterials.cpp
    Private/SandboxMotion.cpp
    Private/SandboxPaths.cpp
    Private/SandboxRenderer.cpp
    Private/SandboxScene.cpp
    Private/SandboxSceneFile.cpp
    Private/SandboxShaders.cpp
    Private/SandboxTools.cpp
    Private/SceneBuilder.cpp
    Private/SceneParts.cpp
    Private/SceneSettings.cpp
    Private/ShadowFilterControl.cpp
    Private/StatusReport.cpp
)
target_include_directories(Sandbox PRIVATE Private)
target_compile_features(Sandbox PRIVATE cxx_std_20)
reality_target_defaults(Sandbox)
reality_link_layers(Sandbox)
# The files read at run time go next to the executable, so that it finds them without paths of the build
# machine. A target of its own, so that a change of a shader or an .ini is copied without relinking.
add_custom_target(SandboxData
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "$<TARGET_FILE_DIR:Sandbox>/Shaders" "$<TARGET_FILE_DIR:Sandbox>/Config"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Core_PBR" "$<TARGET_FILE_DIR:Sandbox>/Shaders/Core_PBR"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Core_UI" "$<TARGET_FILE_DIR:Sandbox>/Shaders/Core_UI"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Culling" "$<TARGET_FILE_DIR:Sandbox>/Shaders/Culling"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Environment" "$<TARGET_FILE_DIR:Sandbox>/Shaders/Environment"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/ForwardPlus" "$<TARGET_FILE_DIR:Sandbox>/Shaders/ForwardPlus"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/GBuffer" "$<TARGET_FILE_DIR:Sandbox>/Shaders/GBuffer"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Gizmos" "$<TARGET_FILE_DIR:Sandbox>/Shaders/Gizmos"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/HZB" "$<TARGET_FILE_DIR:Sandbox>/Shaders/HZB"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/ImGui" "$<TARGET_FILE_DIR:Sandbox>/Shaders/ImGui"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Lighting" "$<TARGET_FILE_DIR:Sandbox>/Shaders/Lighting"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Material" "$<TARGET_FILE_DIR:Sandbox>/Shaders/Material"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Meshlets" "$<TARGET_FILE_DIR:Sandbox>/Shaders/Meshlets"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Outline" "$<TARGET_FILE_DIR:Sandbox>/Shaders/Outline"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/RayTracing" "$<TARGET_FILE_DIR:Sandbox>/Shaders/RayTracing"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Shadows" "$<TARGET_FILE_DIR:Sandbox>/Shaders/Shadows"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Tonemap" "$<TARGET_FILE_DIR:Sandbox>/Shaders/Tonemap"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${PROJECT_SOURCE_DIR}/Config/Engine.ini"
        "${PROJECT_SOURCE_DIR}/Config/Scalability.ini"
        "$<TARGET_FILE_DIR:Sandbox>/Config"
    VERBATIM
)
add_dependencies(SandboxData RealityShaders)

# The source assets of Sandbox, cooked into Assets/ next to the executable. They are cooked again when one of
# them, the list of them or the cooker changes. The cooker only runs at build time, also in Shipping: Sandbox
# does not link it. Without it (REALITY_BUILD_COOKER=OFF) Sandbox runs without assets and says so.
if(TARGET AssetCookerCli)
    set(source_dir "${CMAKE_CURRENT_SOURCE_DIR}/Assets")
    set(cooked_dir "${CMAKE_CURRENT_BINARY_DIR}/CookedAssets")
    set(manifest "${cooked_dir}/Assets.rmanifest")
    file(GLOB_RECURSE assets CONFIGURE_DEPENDS "${source_dir}/*")
    # Only rewritten when the list changes, so that removing a source cooks again too.
    set(asset_list "${CMAKE_CURRENT_BINARY_DIR}/SandboxAssets.txt")
    file(CONFIGURE OUTPUT "${asset_list}" CONTENT "${assets}\n")
    add_custom_command(
        OUTPUT "${manifest}"
        # The cooker leaves the files of previous runs.
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${cooked_dir}"
        COMMAND AssetCookerCli --source "${source_dir}" --output "${cooked_dir}"
        DEPENDS ${assets} "${asset_list}" AssetCookerCli
        COMMENT "Cooking the assets of Sandbox"
        VERBATIM
    )
    add_custom_target(SandboxAssets
        COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${cooked_dir}" "$<TARGET_FILE_DIR:Sandbox>/Assets"
        DEPENDS "${manifest}"
        VERBATIM
    )
    add_dependencies(SandboxData SandboxAssets)
endif()
add_dependencies(Sandbox SandboxData)

# Measures the reference scene and writes build/<preset>/Benchmark/Benchmark.md, with the rows of
# docs/architecture/performance.md, and Benchmark.csv, with every frame. The one command of the measurement:
#   cmake --build --preset windows-shipping --target Benchmark
# It is not a test: it takes some minutes and needs the GPU of the budgets, idle.
add_custom_target(Benchmark
    COMMAND Sandbox --cvar sys.Sandbox.Benchmark=true
        --cvar "sys.Sandbox.Benchmark.Output=${PROJECT_BINARY_DIR}/Benchmark"
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
    USES_TERMINAL
    VERBATIM
)
add_dependencies(Benchmark Sandbox)
