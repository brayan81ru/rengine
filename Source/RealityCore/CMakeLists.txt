add_library(RealityCore STATIC
    Private/RealityCoreModule.cpp
)

target_include_directories(RealityCore
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityCore PUBLIC cxx_std_20)
target_compile_definitions(RealityCore PUBLIC REALITY_SHIPPING=$<BOOL:${REALITY_SHIPPING}>)
reality_target_defaults(RealityCore)
