add_library(RealityAI STATIC
    Private/RealityAIModule.cpp
)

target_include_directories(RealityAI
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityAI PUBLIC cxx_std_20)
reality_target_defaults(RealityAI)

target_link_libraries(RealityAI
    PUBLIC
        RealityCore
)
