# The editor (docs/roadmap/MASTER_PLAN.md, phase E). Only outside of Shipping (REALITY_BUILD_EDITOR), and no module
# may depend on it (cmake/RealityLayers.cmake).
add_executable(Editor
    Private/Main.cpp
)
target_compile_features(Editor PRIVATE cxx_std_20)
reality_target_defaults(Editor)
reality_link_layers(Editor)
