add_library(RealityRenderer STATIC
    Private/Culling/CpuCulling.cpp
    Private/Culling/CullingReadback.cpp
    Private/Culling/CullingSettings.cpp
    Private/Culling/CullingView.cpp
    Private/Culling/InstanceBounds.cpp
    Private/Culling/InstanceCulling.cpp
    Private/Culling/LodMetric.cpp
    Private/Deferred/DebugViewPass.cpp
    Private/Deferred/DeferredGeometry.cpp
    Private/Deferred/FrameBuffers.cpp
    Private/Deferred/GBuffer.cpp
    Private/Deferred/IndirectMeshPass.cpp
    Private/Deferred/TemporalJitter.cpp
    Private/Environment/DfgLut.cpp
    Private/Environment/EnvironmentMaps.cpp
    Private/Environment/EnvironmentPrefilter.cpp
    Private/Environment/SkyPass.cpp
    Private/ForwardPlus/ForwardPass.cpp
    Private/ForwardPlus/LightGrid.cpp
    Private/ForwardPlus/LightGridLayout.cpp
    Private/ForwardPlus/LightGridSettings.cpp
    Private/ForwardPlus/PunctualLightDistance.cpp
    Private/ForwardPlus/PunctualLightList.cpp
    Private/ForwardPlus/TranslucentDrawList.cpp
    Private/Gizmos/GizmoDrawList.cpp
    Private/Gizmos/GizmoPass.cpp
    Private/GpuScene/DrawBatches.cpp
    Private/GpuScene/GeometryPool.cpp
    Private/GpuScene/GpuScene.cpp
    Private/GpuScene/MeshTables.cpp
    Private/GpuScene/PersistentBuffer.cpp
    Private/GpuScene/ProxyMaterials.cpp
    Private/GpuScene/RangeAllocator.cpp
    Private/GpuScene/SceneBindings.cpp
    Private/GpuScene/SceneBufferIds.cpp
    Private/Hzb/HzbPass.cpp
    Private/ImGui/ImGuiRenderer.cpp
    Private/Lighting/LightingBindings.cpp
    Private/Lighting/LightingPass.cpp
    Private/Material/MaterialFileReader.cpp
    Private/Material/MaterialLibrary.cpp
    Private/Material/MaterialPrograms.cpp
    Private/Meshlets/ClusterCulling.cpp
    Private/Meshlets/MeshletSettings.cpp
    Private/Outline/OutlinePass.cpp
    Private/Outline/OutlineSettings.cpp
    Private/Preview/TexturePreviewPass.cpp
    Private/RayTracing/RayTracingDebugPass.cpp
    Private/RayTracing/RayTracingMeshes.cpp
    Private/RayTracing/RayTracingScene.cpp
    Private/Renderer/SceneRenderer.cpp
    Private/Renderer/SharedRenderResources.cpp
    Private/RendererLogCategories.cpp
    Private/Resources/BindingLayoutCache.cpp
    Private/Resources/DynamicBuffer.cpp
    Private/Resources/GpuFactory.cpp
    Private/Resources/MaterialSamplers.cpp
    Private/Resources/SceneResources.cpp
    Private/Resources/TextureFormat.cpp
    Private/Resources/TextureResources.cpp
    Private/Scene/RelativeScene.cpp
    Private/Shadows/CascadeCache.cpp
    Private/Shadows/CascadeLayout.cpp
    Private/Shadows/CascadeSettings.cpp
    Private/Shadows/CascadedShadows.cpp
    Private/Shadows/LightBasis.cpp
    Private/Shadows/LocalShadowCache.cpp
    Private/Shadows/LocalShadowDebugPass.cpp
    Private/Shadows/LocalShadowLayout.cpp
    Private/Shadows/LocalShadowPlanner.cpp
    Private/Shadows/LocalShadowSettings.cpp
    Private/Shadows/LocalShadows.cpp
    Private/Shadows/RayShadowSettings.cpp
    Private/Shadows/RayTracedShadows.cpp
    Private/Shadows/ShadowAtlas.cpp
    Private/Shadows/ShadowAtlasAllocator.cpp
    Private/Shadows/ShadowBiasSettings.cpp
    Private/Shadows/ShadowCeilingPass.cpp
    Private/Shadows/ShadowDebugPass.cpp
    Private/Shadows/ShadowDepthPass.cpp
    Private/Shadows/ShadowFilterSettings.cpp
    Private/Shadows/ShadowMaps.cpp
    Private/Shadows/ShadowMaskPass.cpp
    Private/Shadows/ShadowSampleDisk.cpp
    Private/Shadows/ShadowTextureFactory.cpp
    Private/Startup/StartupScreen.cpp
    Private/Startup/StartupScreenStyle.cpp
    Private/Tonemap/TonemapPass.cpp
    Private/UI/TextLayout.cpp
    Private/UI/UiDrawList.cpp
    Private/UI/UiPass.cpp
)

# As a header set so that CMake can check that each header compiles on its own. Not part of the default build:
#   cmake --build --preset <preset> --target RealityRenderer_verify_interface_header_sets
target_sources(RealityRenderer
    PUBLIC FILE_SET HEADERS
    BASE_DIRS Public
    FILES
        Public/RealityRenderer/ImGui/ImGuiAssetImage.h
        Public/RealityRenderer/ImGui/ImGuiDraw.h
        Public/RealityRenderer/ImGui/ImGuiImage.h
        Public/RealityRenderer/ImGui/ImGuiProxy.h
        Public/RealityRenderer/ImGui/ImGuiRenderer.h
        Public/RealityRenderer/ImGui/ImGuiTextureId.h
        Public/RealityRenderer/ImGui/ImGuiTextureUpdate.h
        Public/RealityRenderer/ImGui/ImGuiVertex.h
        Public/RealityRenderer/Preview/TexturePreviewChannel.h
        Public/RealityRenderer/Preview/TexturePreviewProxy.h
        Public/RealityRenderer/Renderer/GpuCullingStats.h
        Public/RealityRenderer/Renderer/SceneDebugView.h
        Public/RealityRenderer/Renderer/SceneRenderer.h
        Public/RealityRenderer/Renderer/SceneRendererStats.h
        Public/RealityRenderer/Renderer/ShadowFilter.h
        Public/RealityRenderer/Renderer/TonemapMode.h
        Public/RealityRenderer/Scene/CameraProxy.h
        Public/RealityRenderer/Scene/DirectionalLightProxy.h
        Public/RealityRenderer/Scene/EnvironmentProxy.h
        Public/RealityRenderer/Scene/MaterialParameterChange.h
        Public/RealityRenderer/Scene/MeshInstance.h
        Public/RealityRenderer/Scene/MeshProxy.h
        Public/RealityRenderer/Scene/PunctualLightProxy.h
        Public/RealityRenderer/Scene/PunctualLightType.h
        Public/RealityRenderer/Scene/RelativeCamera.h
        Public/RealityRenderer/Scene/RelativeScene.h
        Public/RealityRenderer/Scene/SceneAssetUpdates.h
        Public/RealityRenderer/Scene/SceneProxy.h
        Public/RealityRenderer/Scene/SceneViewSettings.h
        Public/RealityRenderer/Startup/StartupScreen.h
        Public/RealityRenderer/Startup/StartupScreenProxy.h
        Public/RealityRenderer/Startup/StartupScreenStyle.h
        Public/RealityRenderer/UI/TextLayout.h
        Public/RealityRenderer/UI/TextMetrics.h
        Public/RealityRenderer/UI/TextStyle.h
        Public/RealityRenderer/UI/UiFilter.h
        Public/RealityRenderer/UI/UiProxy.h
        Public/RealityRenderer/UI/UiQuad.h
        Public/RealityRenderer/UI/UiQuadKind.h
        Public/RealityRenderer/UI/UiRect.h
)
set_target_properties(RealityRenderer PROPERTIES VERIFY_INTERFACE_HEADER_SETS ON)

target_include_directories(RealityRenderer
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityRenderer PUBLIC cxx_std_20)
reality_target_defaults(RealityRenderer)

reality_link_layers(RealityRenderer)

# The layouts of the structs that the shaders share with ShaderTypes/, checked where each one is filled.
target_link_libraries(RealityRenderer PRIVATE RealityShaderLayouts)
