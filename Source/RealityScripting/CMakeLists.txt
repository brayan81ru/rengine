add_library(RealityScripting STATIC
    Private/RealityScriptingModule.cpp
)

target_include_directories(RealityScripting
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityScripting PUBLIC cxx_std_20)
reality_target_defaults(RealityScripting)

target_link_libraries(RealityScripting
    PUBLIC
        RealityCore
)
