add_library(RealityEditorUI STATIC
    Private/EditorUiLogCategories.cpp
    Private/Bars/MainMenuBar.cpp
    Private/Bars/StatusBar.cpp
    Private/Commands/CommandRegistry.cpp
    Private/Commands/ShortcutText.cpp
    Private/Panels/PanelHost.cpp
    Private/Dialogs/DialogManager.cpp
    Private/Gallery/WidgetGallery.cpp
    Private/Icons/IconDrawing.cpp
    Private/Theme/EditorFonts.cpp
    Private/Theme/EditorSkins.cpp
    Private/Theme/EditorTheme.cpp
    Private/Theme/FontScope.cpp
    Private/Toasts/ToastManager.cpp
    Private/Widgets/Badge.cpp
    Private/Widgets/Button.cpp
    Private/Widgets/CheckboxField.cpp
    Private/Widgets/ColorField.cpp
    Private/Widgets/ComboField.cpp
    Private/Widgets/ComponentSection.cpp
    Private/Widgets/ContextMenu.cpp
    Private/Widgets/CurveField.cpp
    Private/Widgets/EditTracker.cpp
    Private/Widgets/FieldDrawing.cpp
    Private/Widgets/GradientField.cpp
    Private/Widgets/HelpText.cpp
    Private/Widgets/IconButton.cpp
    Private/Widgets/MenuItem.cpp
    Private/Widgets/NumberDrag.cpp
    Private/Widgets/NumericField.cpp
    Private/Widgets/PropertyRow.cpp
    Private/Widgets/SearchField.cpp
    Private/Widgets/Section.cpp
    Private/Widgets/Splitter.cpp
    Private/Widgets/SplitterHandle.cpp
    Private/Widgets/TextEditing.cpp
    Private/Widgets/TextField.cpp
    Private/Widgets/ToolbarItems.cpp
    Private/Widgets/VectorField.cpp
)

# The fonts and the icons travel inside the executable (Resources/, registered in third_party/NOTICES.md).
set(embedded_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(embed_script "${PROJECT_SOURCE_DIR}/cmake/EmbedBinary.cmake")
function(reality_embed_resource file name)
    set(input "${CMAKE_CURRENT_SOURCE_DIR}/Resources/${file}")
    set(output "${embedded_dir}/Embedded/${name}.h")
    add_custom_command(
        OUTPUT "${output}"
        COMMAND "${CMAKE_COMMAND}"
            "-DINPUT=${input}"
            "-DOUTPUT=${output}"
            "-DNAMESPACE=reality::editorui::embedded"
            "-DVARIABLE=k${name}"
            -P "${embed_script}"
        DEPENDS "${input}" "${embed_script}"
        COMMENT "Embedding ${file}"
        VERBATIM
    )
    target_sources(RealityEditorUI PRIVATE "${output}")
endfunction()

reality_embed_resource(Fonts/Roboto-Regular.ttf RobotoRegular)
reality_embed_resource(Fonts/Roboto-Medium.ttf RobotoMedium)
reality_embed_resource(Fonts/Roboto-Bold.ttf RobotoBold)
reality_embed_resource(Icons/Phosphor.ttf Phosphor)

# As a header set so that CMake can check that each header compiles on its own. Not part of the default build:
#   cmake --build --preset <preset> --target RealityEditorUI_verify_interface_header_sets
target_sources(RealityEditorUI
    PUBLIC FILE_SET HEADERS
    BASE_DIRS Public
    FILES
        Public/RealityEditorUI/Bars/BarMetrics.h
        Public/RealityEditorUI/Bars/MainMenuBar.h
        Public/RealityEditorUI/Bars/StatusBar.h
        Public/RealityEditorUI/Commands/CommandDesc.h
        Public/RealityEditorUI/Commands/CommandRegistry.h
        Public/RealityEditorUI/Commands/ShortcutContext.h
        Public/RealityEditorUI/Commands/ShortcutText.h
        Public/RealityEditorUI/Panels/PanelDesc.h
        Public/RealityEditorUI/Panels/PanelHost.h
        Public/RealityEditorUI/Panels/PanelHostMetrics.h
        Public/RealityEditorUI/Panels/PanelRegion.h
        Public/RealityEditorUI/Dialogs/DialogManager.h
        Public/RealityEditorUI/Gallery/WidgetGallery.h
        Public/RealityEditorUI/Icons/Icon.h
        Public/RealityEditorUI/Icons/IconCodepoint.h
        Public/RealityEditorUI/Icons/IconDrawing.h
        Public/RealityEditorUI/Theme/EditorFonts.h
        Public/RealityEditorUI/Theme/EditorMetrics.h
        Public/RealityEditorUI/Theme/EditorPalette.h
        Public/RealityEditorUI/Theme/EditorSkin.h
        Public/RealityEditorUI/Theme/EditorSkins.h
        Public/RealityEditorUI/Theme/EditorTheme.h
        Public/RealityEditorUI/Theme/FontRole.h
        Public/RealityEditorUI/Theme/FontScope.h
        Public/RealityEditorUI/Theme/MessageSeverity.h
        Public/RealityEditorUI/Theme/ScaleMetrics.h
        Public/RealityEditorUI/Toasts/ToastManager.h
        Public/RealityEditorUI/Widgets/Badge.h
        Public/RealityEditorUI/Widgets/Button.h
        Public/RealityEditorUI/Widgets/CheckboxField.h
        Public/RealityEditorUI/Widgets/ColorField.h
        Public/RealityEditorUI/Widgets/ComboField.h
        Public/RealityEditorUI/Widgets/ContextMenu.h
        Public/RealityEditorUI/Widgets/CurveField.h
        Public/RealityEditorUI/Widgets/EditResult.h
        Public/RealityEditorUI/Widgets/GradientField.h
        Public/RealityEditorUI/Widgets/HelpText.h
        Public/RealityEditorUI/Widgets/IconButton.h
        Public/RealityEditorUI/Widgets/MenuItem.h
        Public/RealityEditorUI/Widgets/NumericField.h
        Public/RealityEditorUI/Widgets/NumericFieldDesc.h
        Public/RealityEditorUI/Widgets/NumericValue.h
        Public/RealityEditorUI/Widgets/SearchField.h
        Public/RealityEditorUI/Widgets/Section.h
        Public/RealityEditorUI/Widgets/Splitter.h
        Public/RealityEditorUI/Widgets/SplitterAxis.h
        Public/RealityEditorUI/Widgets/SplitterHandle.h
        Public/RealityEditorUI/Widgets/TextField.h
        Public/RealityEditorUI/Widgets/ToolbarItems.h
        Public/RealityEditorUI/Widgets/VectorField.h
        Public/RealityEditorUI/Widgets/ComponentSection.h
        Public/RealityEditorUI/Widgets/PropertyRow.h
)
set_target_properties(RealityEditorUI PROPERTIES VERIFY_INTERFACE_HEADER_SETS ON)

target_include_directories(RealityEditorUI
    PUBLIC Public
    PRIVATE Private "${embedded_dir}"
)
target_compile_features(RealityEditorUI PUBLIC cxx_std_20)
reality_target_defaults(RealityEditorUI)

reality_link_layers(RealityEditorUI)

# PUBLIC: the theme and the widgets have Dear ImGui types in their headers.
find_package(imgui CONFIG REQUIRED)
target_link_libraries(RealityEditorUI PUBLIC imgui::imgui)
