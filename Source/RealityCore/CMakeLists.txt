# The only place that selects OS specific sources.
if(WIN32)
    set(platform_dir Windows)
elseif(APPLE)
    set(platform_dir Mac)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(platform_dir Linux)
else()
    message(FATAL_ERROR "Unsupported platform: ${CMAKE_SYSTEM_NAME}")
endif()

find_package(Threads REQUIRED)
find_package(glm CONFIG REQUIRED)

add_library(RealityCore STATIC
    Private/Assert/Assert.cpp
    Private/Config/ConfigSession.cpp
    Private/Config/CVarCommandLine.cpp
    Private/Config/CVarIniFile.cpp
    Private/Config/IniDocument.cpp
    Private/Config/IniLine.cpp
    Private/Config/LogCategoryCVars.cpp
    Private/Config/ScalabilityController.cpp
    Private/CVar/CVar.cpp
    Private/CVar/CVarEntry.cpp
    Private/CVar/CVarRegistry.cpp
    Private/CVar/CVarSubscription.cpp
    Private/CVar/CVarText.cpp
    Private/Input/GamepadDeadZone.cpp
    Private/Input/InputSystem.cpp
    Private/Log/ConsoleLogSink.cpp
    Private/Log/CoreLogCategories.cpp
    Private/Log/LogCategoryRegistry.cpp
    Private/Log/FileLogSink.cpp
    Private/Log/LogFormatter.cpp
    Private/Log/Logger.cpp
    Private/Math/Aabb.cpp
    Private/Math/Frustum.cpp
    Private/Math/WorldOrigin.cpp
    Private/Math/WorldTransform.cpp
    Private/Memory/FrameAllocator.cpp
    Private/Memory/LinearAllocator.cpp
    Private/Memory/PoolAllocator.cpp
    Private/Memory/StackAllocator.cpp
    Private/Platform/FileSystem.cpp
    Private/Platform/Paths.cpp
    Private/Platform/Utf8.cpp
    Private/Reflection/BuiltInTypes.cpp
    Private/Reflection/TypeRegistry.cpp
    Private/Serialization/ArchiveDataReader.cpp
    Private/Serialization/ArchiveDataWriter.cpp
    Private/Serialization/ArchiveSchema.cpp
    Private/Serialization/ArchiveSchemaWriter.cpp
    Private/Serialization/ArchiveSerializer.cpp
    Private/Serialization/BinaryReader.cpp
    Private/Serialization/BinaryWriter.cpp
    Private/Threading/TaskGraph.cpp
    Private/Threading/TaskQueue.cpp
    Private/Threading/TaskSignal.cpp
    Private/Threading/ThreadPool.cpp
    Private/Platform/${platform_dir}/PlatformCommandLine.cpp
    Private/Platform/${platform_dir}/PlatformConsole.cpp
    Private/Platform/${platform_dir}/PlatformDebug.cpp
    Private/Platform/${platform_dir}/PlatformFile.cpp
    Private/Platform/${platform_dir}/PlatformPaths.cpp
    Private/Platform/${platform_dir}/PlatformProcess.cpp
)

# What Linux and macOS share of running processes.
if(NOT WIN32)
    target_sources(RealityCore PRIVATE Private/Platform/Posix/PosixChildProcess.cpp)
endif()

target_include_directories(RealityCore
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityCore PUBLIC cxx_std_20)
target_compile_definitions(RealityCore PUBLIC
    REALITY_SHIPPING=$<BOOL:${REALITY_SHIPPING}>
    # Required by RealityCore/Math/Glm.h.
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    GLM_FORCE_EXPLICIT_CTOR
)
# Header only: the compiled GLM library is built without the GLM_FORCE_* macros above, so linking it
# would mix two configurations of the same symbols.
target_link_libraries(RealityCore PUBLIC Threads::Threads glm::glm-header-only)
if(WIN32)
    target_link_libraries(RealityCore PRIVATE shell32 ole32)
endif()
reality_target_defaults(RealityCore)
