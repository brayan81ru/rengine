add_library(RealityAudio STATIC
    Private/RealityAudioModule.cpp
)

target_include_directories(RealityAudio
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityAudio PUBLIC cxx_std_20)
reality_target_defaults(RealityAudio)

reality_link_layers(RealityAudio)
