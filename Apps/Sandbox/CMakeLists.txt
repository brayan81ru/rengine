# Incremental demo of the engine (docs/roadmap/MASTER_PLAN.md). Uses only the public API of the modules,
# and no module may depend on it (cmake/RealityLayers.cmake).
add_executable(Sandbox
    Private/BackgroundColor.cpp
    Private/ControlsHelp.cpp
    Private/GraphicsContext.cpp
    Private/Main.cpp
    Private/ProceduralTexture.cpp
    Private/QuadRenderer.cpp
    Private/SandboxApplication.cpp
    Private/SandboxController.cpp
    Private/SandboxFrameRenderer.cpp
    Private/SandboxLayout.cpp
    Private/SandboxLog.cpp
    Private/SandboxPaths.cpp
    Private/SandboxRenderer.cpp
    Private/SandboxShaders.cpp
    Private/StatusReport.cpp
    Private/TextureGallery.cpp
)
target_include_directories(Sandbox PRIVATE Private)
target_compile_features(Sandbox PRIVATE cxx_std_20)
reality_target_defaults(Sandbox)
reality_link_layers(Sandbox)
# The C++ structs of the shaders are checked against the layouts that the shader cooker reads.
target_link_libraries(Sandbox PRIVATE RealityShaderLayouts)

# The files read at run time go next to the executable, so that it finds them without paths of the build
# machine. A target of its own, so that a change of a shader or an .ini is copied without relinking.
add_custom_target(SandboxData
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "$<TARGET_FILE_DIR:Sandbox>/Shaders/Sandbox" "$<TARGET_FILE_DIR:Sandbox>/Config"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/Sandbox/Quad.mainVS.spv"
        "${REALITY_SHADER_OUTPUT_DIR}/Sandbox/Quad.mainPS.spv"
        "$<TARGET_FILE_DIR:Sandbox>/Shaders/Sandbox"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${PROJECT_SOURCE_DIR}/Config/Engine.ini"
        "${PROJECT_SOURCE_DIR}/Config/Scalability.ini"
        "$<TARGET_FILE_DIR:Sandbox>/Config"
    VERBATIM
)
add_dependencies(SandboxData RealityShaders)
add_dependencies(Sandbox SandboxData)
