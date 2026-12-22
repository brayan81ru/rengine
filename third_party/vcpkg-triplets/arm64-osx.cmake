# Overlay of the vcpkg triplet of the same name (microsoft/vcpkg at the manifest baseline, MIT), plus
# the floating-point rule of the cooker. See docs/formats/README.md, "Salida determinista".
set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)

set(VCPKG_CMAKE_SYSTEM_NAME Darwin)
set(VCPKG_OSX_ARCHITECTURES arm64)

# Floating-point rule of the cooker (docs/formats/README.md, "Salida determinista"): the libraries that
# compute the cooked bytes must not contract a * b + c into a fused multiply-add. GCC does it by default
# where there is FMA, and ARM64 always has it. MSVC does not with its default /fp:precise, so Windows
# needs no overlay. vcpkg evaluates a triplet once per port, with PORT set.
# Written here and not in an included file: the package ABI only hashes the triplet file.
if(PORT MATCHES "^(assimp|imath|meshoptimizer|mikktspace|msdfgen|openexr|openjph)$")
    set(VCPKG_C_FLAGS "-ffp-contract=off")
    set(VCPKG_CXX_FLAGS "-ffp-contract=off")
endif()
