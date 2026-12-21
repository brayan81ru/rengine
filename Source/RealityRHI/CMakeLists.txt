add_library(RealityRHI STATIC
    Private/RealityRHIModule.cpp
)

target_include_directories(RealityRHI
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityRHI PUBLIC cxx_std_20)

target_link_libraries(RealityRHI
    PUBLIC
        RealityCore
)
