add_library(RealityEngine STATIC
    Private/RealityEngineModule.cpp
)

target_include_directories(RealityEngine
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityEngine PUBLIC cxx_std_20)

target_link_libraries(RealityEngine
    PUBLIC
        RealityCore
        RealityRHI
        RealityRenderCore
        RealityRenderer
        RealityPhysics
        RealityAudio
        RealityAI
        RealityScripting
)
