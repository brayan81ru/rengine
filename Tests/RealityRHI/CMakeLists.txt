# Some tests count the allocations of GLFW, so they use it directly.
find_package(glfw3 CONFIG REQUIRED)

reality_add_test(RealityRHI
    Platform/CountingGlfwAllocator.cpp
    Platform/NativeWindowTest.cpp
    Platform/WindowLeakTest.cpp
    Platform/WindowTest.cpp
    # Shared with the RealityCore tests.
    ../RealityCore/ScopedAssertRecorder.cpp
)
target_link_libraries(RealityRHITests PRIVATE glfw)
target_compile_definitions(RealityRHITests PRIVATE GLFW_INCLUDE_NONE)

if(WIN32)
    target_sources(RealityRHITests PRIVATE Platform/Windows/NativeWindowResourceTest.cpp)
    target_link_libraries(RealityRHITests PRIVATE user32)
endif()
