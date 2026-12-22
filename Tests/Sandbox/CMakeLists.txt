# The logic of Apps/Sandbox that needs no window: its sources are built into the test.
set(sandbox_dir "${PROJECT_SOURCE_DIR}/Apps/Sandbox/Private")
add_executable(SandboxTests
    "${PROJECT_SOURCE_DIR}/Tests/TestMain.cpp"
    "${sandbox_dir}/BackgroundColor.cpp"
    "${sandbox_dir}/ProceduralTexture.cpp"
    "${sandbox_dir}/SandboxController.cpp"
    "${sandbox_dir}/SandboxLayout.cpp"
    SandboxControllerTest.cpp
    SandboxImageTest.cpp
    # Shared with the RealityCore tests.
    ../RealityCore/FakeInputSource.cpp
)
target_include_directories(SandboxTests PRIVATE "${sandbox_dir}" "${PROJECT_SOURCE_DIR}/Tests/RealityCore")
target_compile_features(SandboxTests PRIVATE cxx_std_20)
reality_target_defaults(SandboxTests)
target_link_libraries(SandboxTests PRIVATE RealityRHI doctest::doctest)
add_test(NAME Sandbox.Unit COMMAND SandboxTests)

# The real application for a few frames with synchronization validation. It fails on validation errors
# and is skipped without a window system or a GPU. With cooked assets, it also fails if the 3D scene was never
# drawn. The second run covers the 2D view.
set(smoke_args --cvar r.Device.Validation=2)
set(scene_args "")
if(REALITY_BUILD_COOKER)
    set(scene_args --cvar sys.Sandbox.RequireScene=true)
endif()
add_test(NAME Sandbox.Smoke
    COMMAND Sandbox --cvar sys.Sandbox.ExitAfterFrames=120 ${smoke_args} ${scene_args})
add_test(NAME Sandbox.Smoke2D
    COMMAND Sandbox --cvar sys.Sandbox.ExitAfterFrames=30 --cvar sys.Sandbox.View=1 ${smoke_args})
set_tests_properties(Sandbox.Smoke Sandbox.Smoke2D PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
