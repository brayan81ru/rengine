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
# and is skipped without a window system or a GPU.
add_test(NAME Sandbox.Smoke
    COMMAND Sandbox --cvar sys.Sandbox.ExitAfterFrames=60 --cvar r.Device.Validation=2)
set_tests_properties(Sandbox.Smoke PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
