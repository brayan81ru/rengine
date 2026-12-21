add_library(RealityRenderer STATIC
    Private/RealityRendererModule.cpp
)

target_include_directories(RealityRenderer
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityRenderer PUBLIC cxx_std_20)
reality_target_defaults(RealityRenderer)

reality_link_layers(RealityRenderer)
