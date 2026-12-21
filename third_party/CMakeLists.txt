# Third-party code built from source. First-party warning settings do not apply here.
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/nvrhi/CMakeLists.txt")
    message(FATAL_ERROR "third_party/nvrhi is empty. Run: git submodule update --init")
endif()

# Vulkan-Headers come from the vcpkg manifest, so NVRHI never downloads anything.
find_package(VulkanHeaders CONFIG REQUIRED)

# Cache variables: NVRHI's old policy level makes option() ignore normal variables.
set(NVRHI_INSTALL OFF CACHE BOOL "" FORCE)
set(NVRHI_BUILD_SHARED OFF CACHE BOOL "" FORCE)
set(NVRHI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(NVRHI_WITH_VALIDATION ON CACHE BOOL "" FORCE)
set(NVRHI_WITH_VULKAN ON CACHE BOOL "" FORCE)
set(NVRHI_WITH_DX12 OFF CACHE BOOL "" FORCE)
set(NVRHI_WITH_RTXMU OFF CACHE BOOL "" FORCE)
set(NVRHI_WITH_NVAPI OFF CACHE BOOL "" FORCE)
set(NVRHI_WITH_AFTERMATH OFF CACHE BOOL "" FORCE)
set(NVRHI_FETCH_VULKAN_HEADERS OFF CACHE BOOL "" FORCE)

add_subdirectory(nvrhi SYSTEM)
