add_library(RealityRenderCore STATIC
    Private/Bindings/BindingSetCache.cpp
    Private/RDG/RdgAccessRules.cpp
    Private/RDG/RdgCompileOptions.cpp
    Private/RDG/RdgCompiler.cpp
    Private/RDG/RdgExecutor.cpp
    Private/RDG/RdgGpuTimer.cpp
    Private/RDG/RdgPassBuilder.cpp
    Private/RDG/RdgPassContext.cpp
    Private/RDG/RenderGraph.cpp
    Private/RenderCoreLogCategories.cpp
    Private/RenderThread/RenderThread.cpp
    Private/Shaders/GeneratedShaderSource.cpp
    Private/Shaders/PipelineBuilder.cpp
    Private/Shaders/PipelineCacheSaver.cpp
    Private/Shaders/PipelineCompileQueue.cpp
    Private/Shaders/PipelineKeyBuilder.cpp
    Private/Shaders/PipelineLibrary.cpp
    Private/Shaders/PipelineRequestEquality.cpp
    Private/Shaders/ShaderDirectory.cpp
    Private/Shaders/ShaderKey.cpp
    Private/Shaders/ShaderLayoutCheck.cpp
    Private/Shaders/ShaderLibrary.cpp
    Private/Shaders/ShaderPermutation.cpp
    Private/Shaders/SpirvReflector.cpp
    Private/Shaders/SpirvStructureCheck.cpp
    Private/Transient/NvrhiTransientBackend.cpp
    Private/Transient/TransientAllocator.cpp
    Private/Transient/TransientCVars.cpp
    Private/Transient/TransientKey.cpp
    Private/Transient/TransientPlacer.cpp
    Private/Transient/TransientResourcePool.cpp
)

# As a header set so that CMake can check that each header compiles on its own. Not part of the default build:
#   cmake --build --preset <preset> --target RealityRenderCore_verify_interface_header_sets
target_sources(RealityRenderCore
    PUBLIC FILE_SET HEADERS
    BASE_DIRS Public
    FILES
        Public/RealityRenderCore/Bindings/BindingSetCache.h
        Public/RealityRenderCore/RDG/RdgAccelStructId.h
        Public/RealityRenderCore/RDG/RdgAccess.h
        Public/RealityRenderCore/RDG/RdgAccessRules.h
        Public/RealityRenderCore/RDG/RdgBufferDesc.h
        Public/RealityRenderCore/RDG/RdgBufferId.h
        Public/RealityRenderCore/RDG/RdgColorAttachment.h
        Public/RealityRenderCore/RDG/RdgCompiledGraph.h
        Public/RealityRenderCore/RDG/RdgCompileOptions.h
        Public/RealityRenderCore/RDG/RdgCompiler.h
        Public/RealityRenderCore/RDG/RdgDependency.h
        Public/RealityRenderCore/RDG/RdgDepthAttachment.h
        Public/RealityRenderCore/RDG/RdgExecutor.h
        Public/RealityRenderCore/RDG/RdgExternalStates.h
        Public/RealityRenderCore/RDG/RdgGpuTimer.h
        Public/RealityRenderCore/RDG/RdgGroupTiming.h
        Public/RealityRenderCore/RDG/RdgLifetime.h
        Public/RealityRenderCore/RDG/RdgLoad.h
        Public/RealityRenderCore/RDG/RdgPass.h
        Public/RealityRenderCore/RDG/RdgPassBuilder.h
        Public/RealityRenderCore/RDG/RdgPassContext.h
        Public/RealityRenderCore/RDG/RdgPassFlags.h
        Public/RealityRenderCore/RDG/RdgPassFunction.h
        Public/RealityRenderCore/RDG/RdgPassGroup.h
        Public/RealityRenderCore/RDG/RdgPassId.h
        Public/RealityRenderCore/RDG/RdgPassKind.h
        Public/RealityRenderCore/RDG/RdgResource.h
        Public/RealityRenderCore/RDG/RdgResourceAccess.h
        Public/RealityRenderCore/RDG/RdgResourceType.h
        Public/RealityRenderCore/RDG/RdgTextureDesc.h
        Public/RealityRenderCore/RDG/RdgTextureId.h
        Public/RealityRenderCore/RDG/RdgTransition.h
        Public/RealityRenderCore/RDG/RenderGraph.h
        Public/RealityRenderCore/RenderThread/ProxyBuffer.h
        Public/RealityRenderCore/RenderThread/RenderFrame.h
        Public/RealityRenderCore/RenderThread/RenderThread.h
        Public/RealityRenderCore/RenderThread/RenderThreadStats.h
        Public/RealityRenderCore/Shaders/ComputePipelineId.h
        Public/RealityRenderCore/Shaders/ComputePipelineRequest.h
        Public/RealityRenderCore/Shaders/GeneratedShaderSource.h
        Public/RealityRenderCore/Shaders/GraphicsPipelineId.h
        Public/RealityRenderCore/Shaders/GraphicsPipelineRequest.h
        Public/RealityRenderCore/Shaders/IShaderSource.h
        Public/RealityRenderCore/Shaders/MeshletPipelineId.h
        Public/RealityRenderCore/Shaders/MeshletPipelineRequest.h
        Public/RealityRenderCore/Shaders/PipelineCacheSaver.h
        Public/RealityRenderCore/Shaders/PipelineKey.h
        Public/RealityRenderCore/Shaders/PipelineProgress.h
        Public/RealityRenderCore/Shaders/PipelineUrgency.h
        Public/RealityRenderCore/Shaders/PipelineCreationMode.h
        Public/RealityRenderCore/Shaders/PipelineLibrary.h
        Public/RealityRenderCore/Shaders/PipelineLibraryStats.h
        Public/RealityRenderCore/Shaders/PipelineStatus.h
        Public/RealityRenderCore/Shaders/Shader.h
        Public/RealityRenderCore/Shaders/ShaderBinding.h
        Public/RealityRenderCore/Shaders/ShaderBindingType.h
        Public/RealityRenderCore/Shaders/ShaderDefine.h
        Public/RealityRenderCore/Shaders/ShaderDirectory.h
        Public/RealityRenderCore/Shaders/ShaderKey.h
        Public/RealityRenderCore/Shaders/ShaderLibrary.h
        Public/RealityRenderCore/Shaders/ShaderPermutation.h
        Public/RealityRenderCore/Shaders/ShaderReflection.h
        Public/RealityRenderCore/Transient/TransientMemoryStats.h
        Public/RealityRenderCore/Transient/TransientRequest.h
        Public/RealityRenderCore/Transient/TransientResource.h
        Public/RealityRenderCore/Transient/TransientResourcePool.h
)

# Compilation of HLSL at run time. Shipping has none of it. It runs dxc as a process: nothing links it.
if(NOT REALITY_SHIPPING)
    target_sources(RealityRenderCore
        PUBLIC FILE_SET HEADERS
        FILES
            Public/RealityRenderCore/Development/HlslCompiler.h
            Public/RealityRenderCore/Development/HlslCompilerDesc.h
            Public/RealityRenderCore/Development/HlslShaderSource.h
            Public/RealityRenderCore/Development/ShaderReloader.h
    )
    target_sources(RealityRenderCore PRIVATE
        Private/Development/HlslCompiler.cpp
        Private/Development/HlslFileScanner.cpp
        Private/Development/HlslShaderSource.cpp
        Private/Development/ShaderReloader.cpp
    )
    # The dxc and the sources of this build, only for the file that runs the compiler.
    set_source_files_properties(Private/Development/HlslCompiler.cpp PROPERTIES COMPILE_DEFINITIONS
        "REALITY_DXC=\"${REALITY_DXC}\";REALITY_SHADER_SOURCE_DIR=\"${REALITY_SHADER_SOURCE_DIR}\";REALITY_SHADER_TARGET_ENV=\"${REALITY_SHADER_TARGET_ENV}\"")
endif()
set_target_properties(RealityRenderCore PROPERTIES VERIFY_INTERFACE_HEADER_SETS ON)

target_include_directories(RealityRenderCore
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityRenderCore PUBLIC cxx_std_20)
reality_target_defaults(RealityRenderCore)

reality_link_layers(RealityRenderCore)

# Only SpirvReflector.cpp includes it.
find_package(unofficial-spirv-reflect CONFIG REQUIRED)
target_link_libraries(RealityRenderCore PRIVATE unofficial::spirv-reflect)
# The port also installs a broken copy of the header at the root of include/, which MSBuild finds through the
# global include directory of vcpkg. With the prefix, every generator gets the right one.
get_target_property(spirv_reflect_include unofficial::spirv-reflect INTERFACE_INCLUDE_DIRECTORIES)
cmake_path(GET spirv_reflect_include PARENT_PATH spirv_reflect_parent)
target_include_directories(RealityRenderCore SYSTEM PRIVATE "${spirv_reflect_parent}")
