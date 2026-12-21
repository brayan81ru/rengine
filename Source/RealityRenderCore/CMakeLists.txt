add_library(RealityRenderCore STATIC
    Private/RealityRenderCoreModule.cpp
)

target_include_directories(RealityRenderCore
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityRenderCore PUBLIC cxx_std_20)
reality_target_defaults(RealityRenderCore)

target_link_libraries(RealityRenderCore
    PUBLIC
        RealityCore
        RealityRHI
)
