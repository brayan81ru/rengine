add_library(RealityPhysics STATIC
    Private/RealityPhysicsModule.cpp
)

target_include_directories(RealityPhysics
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityPhysics PUBLIC cxx_std_20)
reality_target_defaults(RealityPhysics)

reality_link_layers(RealityPhysics)
