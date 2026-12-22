add_library(RealityRenderCore STATIC
    Private/RDG/RdgAccessRules.cpp
    Private/RDG/RdgCompileOptions.cpp
    Private/RDG/RdgCompiler.cpp
    Private/RDG/RdgExecutor.cpp
    Private/RDG/RdgGpuTimer.cpp
    Private/RDG/RdgPassBuilder.cpp
    Private/RDG/RdgPassContext.cpp
    Private/RDG/RenderGraph.cpp
    Private/RenderCoreLogCategories.cpp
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
        Public/RealityRenderCore/Transient/TransientMemoryStats.h
        Public/RealityRenderCore/Transient/TransientRequest.h
        Public/RealityRenderCore/Transient/TransientResource.h
        Public/RealityRenderCore/Transient/TransientResourcePool.h
)
set_target_properties(RealityRenderCore PROPERTIES VERIFY_INTERFACE_HEADER_SETS ON)

target_include_directories(RealityRenderCore
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityRenderCore PUBLIC cxx_std_20)
reality_target_defaults(RealityRenderCore)

reality_link_layers(RealityRenderCore)
