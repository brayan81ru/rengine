add_library(RealityEditor STATIC
    Private/EditorLogCategories.cpp
    Private/UI/EditorImGuiCustomization.cpp
)

# As a header set so that CMake can check that each header compiles on its own. Not part of the default build:
#   cmake --build --preset <preset> --target RealityEditor_verify_interface_header_sets
target_sources(RealityEditor
    PUBLIC FILE_SET HEADERS
    BASE_DIRS Public
    FILES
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
