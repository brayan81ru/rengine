# Builds a throwaway project with the shader rules of the repository (cmake/CompileShaders.cmake) and changes its
# files: a layout that C++ and HLSL do not agree on must break the build, and a change of an include must reach it.
#   cmake -DREALITY_CMAKE_DIR=<dir> -DREALITY_SHADER_COOKER=<exe> -DREALITY_DXC=<exe> -DREALITY_SPIRV_VAL=<exe>
#         -DWORK_DIR=<dir> -DGENERATOR=<name> [-DGENERATOR_PLATFORM=<p>] [-DMAKE_PROGRAM=<exe>]
#         [-DCXX_COMPILER=<exe>] -P RunShaderBuild.cmake
cmake_minimum_required(VERSION 3.28)

# With a space and a letter outside ASCII: the dependency files and the tools must survive them.
set(root "${WORK_DIR}/shader build ñ")
set(build "${root}/build")
file(REMOVE_RECURSE "${root}")

file(WRITE "${root}/CMakeLists.txt" [==[
cmake_minimum_required(VERSION 3.28)
project(ShaderBuildCase LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
include("${REALITY_CMAKE_DIR}/CompileShaders.cmake")
reality_compile_shader(SOURCE Case/Layouts.hlsl PROFILE cs_6_6 ENTRY main DEFINES VARIANT=0)
reality_compile_shader(SOURCE Case/Layouts.hlsl PROFILE cs_6_6 ENTRY main DEFINES VARIANT=1)
reality_finish_shaders()
add_library(Check STATIC Check.cpp)
target_link_libraries(Check PRIVATE RealityShaderLayouts)
if(MSVC)
    target_compile_options(Check PRIVATE /W4 /WX /permissive-)
else()
    target_compile_options(Check PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Werror)
endif()
]==])

# Push constants, a constant buffer with nested structs, arrays and matrices, and a structured buffer.
file(WRITE "${root}/Shaders/Case/Layouts.hlsl" [==[
#include "Case/Types.hlsli"

[[vk::push_constant]] Push g_Push;
[[vk::binding(0, 0)]] ConstantBuffer<Frame> g_Frame;
[[vk::binding(1, 0)]] StructuredBuffer<Item> g_Items;
[[vk::binding(2, 0)]] RWStructuredBuffer<float> g_Output;
cbuffer Plain : register(b3, space0)
{
    float2 g_PlainScale;
    uint g_PlainCount;
};

[numthreads(1, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const Item item = g_Items[g_Push.index];
    g_Output[id.x] = item.position.x + item.weight + g_Frame.lights[1].color.x + g_Frame.viewProjection[0][0] +
                     g_Frame.weights[2].x + g_Frame.sun.intensity + g_PlainScale.x + g_PlainCount + VARIANT;
}
]==])

set(types [==[
#include "Case/Inner.hlsli"

struct Frame
{
    float4x4 viewProjection;
    Light sun;
    Light lights[2];
    float4 weights[3];
    float3 eye;
    float time;
};

struct Item
{
    float3 position;
    float weight;
    float2 uv[2];
};
]==])
set(inner [==[
struct Light
{
    float3 color;
    float intensity;
};

// Outside Shaders/, to be tracked too.
#include "../../Outside.hlsli"
]==])
set(outside "struct Push\n{\n    uint index;\n    float scale;\n};\n")
file(WRITE "${root}/Shaders/Case/Types.hlsli" "${types}")
file(WRITE "${root}/Shaders/Case/Inner.hlsli" "${inner}")
file(WRITE "${root}/Outside.hlsli" "${outside}")

set(check [==[
#include <ShaderLayouts/Case/Layouts.h>

#include <array>
#include <cstdint>

namespace
{

struct Push
{
    std::uint32_t index;
    float scale;
};

struct Light
{
    float color[3];
    float intensity;
};

struct Frame
{
    float viewProjection[16];
    Light sun;
    Light lights[2];
    std::array<std::array<float, 4>, 3> weights;
    float eye[3];
    float time;
};

struct Item
{
    float position[3];
    float weight;
    float uv[2][2];
};

struct Plain
{
    float g_PlainScale[2];
    std::uint32_t g_PlainCount;
};

namespace layouts = reality::shaderlayout::Case::Layouts;
static_assert(layouts::Push::Matches<Push>());
static_assert(layouts::Frame::Matches<Frame>());
static_assert(layouts::Item::Matches<Item>());
static_assert(layouts::Plain::Matches<Plain>());

} // namespace
]==])
# The arrays of constant buffers have a stride of 16 bytes: uv[2] of float2 is only tight in a structured buffer.
file(WRITE "${root}/Check.cpp" "${check}")

set(configure -S "${root}" -B "${build}" -G "${GENERATOR}" -DCMAKE_BUILD_TYPE=Debug
    "-DREALITY_CMAKE_DIR=${REALITY_CMAKE_DIR}" "-DREALITY_SHADER_COOKER=${REALITY_SHADER_COOKER}"
    "-DREALITY_DXC=${REALITY_DXC}" "-DREALITY_SPIRV_VAL=${REALITY_SPIRV_VAL}")
if(GENERATOR_PLATFORM)
    list(APPEND configure -A "${GENERATOR_PLATFORM}")
endif()
if(MAKE_PROGRAM AND NOT GENERATOR MATCHES "^Visual Studio")
    list(APPEND configure "-DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}")
endif()
if(CXX_COMPILER AND NOT GENERATOR MATCHES "^Visual Studio")
    list(APPEND configure "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" ${configure}
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Configuration failed:\n${output}")
endif()

# build_case(<step>) must succeed; build_case(<step> <text>) must fail with that text.
function(build_case step)
    execute_process(COMMAND "${CMAKE_COMMAND}" --build "${build}" --config Debug
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
    if(ARGC EQUAL 1)
        if(NOT result EQUAL 0)
            message(FATAL_ERROR "${step}: the build should have passed:\n${output}")
        endif()
    else()
        if(result EQUAL 0)
            message(FATAL_ERROR "${step}: the build should have failed:\n${output}")
        endif()
        string(FIND "${output}" "${ARGV1}" position)
        if(position EQUAL -1)
            message(FATAL_ERROR "${step}: missing \"${ARGV1}\" in:\n${output}")
        endif()
    endif()
    message(STATUS "${step}: as expected")
    # So that the next change is newer than what this build wrote, whatever the resolution of the timestamps.
    execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 1.1)
endfunction()

function(replace path text from to)
    string(REPLACE "${from}" "${to}" changed "${text}")
    if(changed STREQUAL text)
        message(FATAL_ERROR "\"${from}\" is not in the text to change")
    endif()
    file(WRITE "${root}/${path}" "${changed}")
endfunction()

set(spirv "${build}/Shaders/Case/Layouts.main.VARIANT-0.spv")
build_case("coherent layouts")
if(NOT EXISTS "${spirv}" OR NOT EXISTS "${build}/Shaders/Case/Layouts.main.VARIANT-1.spv")
    message(FATAL_ERROR "The permutations were not written with their names")
endif()

# Only an include changes, one that is outside Shaders/ and two levels deep.
replace(Outside.hlsli "${outside}" "uint index;" "uint index;\n    uint added;")
# The expected text is that of the size: C++ lacks the new member, and after that error Apple clang does not go on
# to the offsets of the members that follow.
build_case("changed include, offset" "Push ends at byte 12 in HLSL")
file(WRITE "${root}/Outside.hlsli" "${outside}")
build_case("restored include")

file(SHA256 "${spirv}" before)
replace(Shaders/Case/Inner.hlsli "${inner}" "float intensity;" "float intensity;\n    float4 more;")
build_case("changed struct of a nested include" "Frame ends at byte 224 in HLSL")
file(WRITE "${root}/Shaders/Case/Inner.hlsli" "${inner}")
build_case("restored nested include")
file(SHA256 "${spirv}" after)
if(NOT before STREQUAL after)
    message(FATAL_ERROR "The same sources gave other bytes")
endif()

replace(Check.cpp "${check}" "std::uint32_t index;\n    float scale;" "float scale;\n    std::uint32_t index;")
build_case("members of C++ swapped" "Push.index is at byte 0 in HLSL")

replace(Check.cpp "${check}" "float scale;\n};" "float scale;\n    float extra;\n};")
build_case("C++ struct too big" "Push ends at byte 8 in HLSL")

replace(Check.cpp "${check}" "float uv[2][2];" "float uv[2][4];")
build_case("element of a structured buffer" "Item.uv has a stride of 8 bytes in HLSL")
file(WRITE "${root}/Check.cpp" "${check}")
build_case("restored C++")

# The two permutations lay out the same struct differently: C++ cannot match both.
replace(Outside.hlsli "${outside}" "uint index;" "uint index;\n#if VARIANT\n    uint added;\n#endif")
build_case("permutations that disagree" "has different layouts")

file(REMOVE_RECURSE "${root}")
