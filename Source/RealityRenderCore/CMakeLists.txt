add_library(RealityRenderCore STATIC
    Private/RealityRenderCoreModule.cpp
)

target_include_directories(RealityRenderCore
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityRenderCore PUBLIC cxx_std_20)

target_link_libraries(RealityRenderCore
    PUBLIC
        RealityCore
        RealityRHI
)
