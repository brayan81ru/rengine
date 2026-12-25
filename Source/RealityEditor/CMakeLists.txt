add_library(RealityEditor STATIC
    Private/EditorLogCategories.cpp
    Private/Application/EditorCommandLine.cpp
    Private/Console/ConsoleInput.cpp
    Private/Console/ConsolePanel.cpp
    Private/Console/CVarList.cpp
    Private/Console/CVarPanel.cpp
    Private/Panels/SceneListPanel.cpp
    Private/Panels/PlaceholderPanel.cpp
    Private/Application/EditorMenus.cpp
    Private/Application/LevelToolbar.cpp
    Private/Application/EditorLayoutFile.cpp
    Private/Application/EditorShell.cpp
    Private/Scene/DefaultScene.cpp
    Private/Scene/SceneSession.cpp
    Private/Screenshot/PngEncoder.cpp
    Private/Viewport/EditorCamera.cpp
    Private/Viewport/EditorCameraController.cpp
    Private/Viewport/SceneViewport.cpp
    Private/Viewport/ViewportInput.cpp
    Private/Viewport/ViewportLayout.cpp
    Private/Viewport/ViewportSize.cpp
    Private/Viewport/ViewportToolbar.cpp
    Private/UI/EditorImGuiCustomization.cpp
)

# As a header set so that CMake can check that each header compiles on its own. Not part of the default build:
#   cmake --build --preset <preset> --target RealityEditor_verify_interface_header_sets
target_sources(RealityEditor
    PUBLIC FILE_SET HEADERS
    BASE_DIRS Public
    FILES
        Public/RealityEditor/Console/ConsolePanel.h
        Public/RealityEditor/Console/CVarList.h
        Public/RealityEditor/Console/CVarPanel.h
        Public/RealityEditor/Console/CVarRow.h
        Public/RealityEditor/Panels/SceneListPanel.h
        Public/RealityEditor/Panels/PlaceholderPanel.h
        Public/RealityEditor/Application/EditorMenus.h
        Public/RealityEditor/Application/LevelToolbar.h
        Public/RealityEditor/Application/EditorCommandLine.h
        Public/RealityEditor/Application/EditorLayoutFile.h
        Public/RealityEditor/Application/EditorOptions.h
        Public/RealityEditor/Application/EditorShell.h
        Public/RealityEditor/Scene/DefaultScene.h
        Public/RealityEditor/Scene/SceneSession.h
        Public/RealityEditor/Scene/SceneSessionStatus.h
        Public/RealityEditor/Screenshot/PngEncoder.h
        Public/RealityEditor/Viewport/CameraGesture.h
        Public/RealityEditor/Viewport/CameraInput.h
        Public/RealityEditor/Viewport/EditorCamera.h
        Public/RealityEditor/Viewport/EditorCameraController.h
        Public/RealityEditor/Viewport/SceneViewport.h
        Public/RealityEditor/Viewport/ViewportInput.h
        Public/RealityEditor/Viewport/ViewportLayout.h
        Public/RealityEditor/Viewport/ViewportSize.h
        Public/RealityEditor/Viewport/ViewportToolbar.h
        Public/RealityEditor/UI/EditorImGuiCustomization.h
)
set_target_properties(RealityEditor PROPERTIES VERIFY_INTERFACE_HEADER_SETS ON)

target_include_directories(RealityEditor
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityEditor PUBLIC cxx_std_20)
reality_target_defaults(RealityEditor)

reality_link_layers(RealityEditor)
