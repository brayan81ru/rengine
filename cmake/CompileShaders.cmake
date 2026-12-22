# Build-time HLSL to SPIR-V compilation with the DXC of the Vulkan SDK.
# Provisional: Ticket 4.4 replaces it with the shader cooker.
# DXC is a build tool only; no target links or includes it.

set(REALITY_SHADER_SOURCE_DIR "${PROJECT_SOURCE_DIR}/Shaders")
set(REALITY_SHADER_OUTPUT_DIR "${PROJECT_BINARY_DIR}/Shaders")
set(REALITY_SHADER_TARGET_ENV vulkan1.3)

# The Vulkan SDK wins over PATH: the dxc of the Windows SDK cannot emit SPIR-V.
function(reality_find_shader_tool variable name)
    find_program(${variable} NAMES ${name}
        HINTS "$ENV{VULKAN_SDK}" PATH_SUFFIXES Bin bin NO_DEFAULT_PATH)
    find_program(${variable} NAMES ${name})
    if(NOT ${variable})
        message(FATAL_ERROR "${name} not found. Install the Vulkan SDK and set VULKAN_SDK "
            "(Linux and macOS: source its setup-env.sh), or pass -D${variable}=<path>.")
    endif()
endfunction()

reality_find_shader_tool(REALITY_DXC dxc)
reality_find_shader_tool(REALITY_SPIRV_VAL spirv-val)

set(probe "${PROJECT_BINARY_DIR}/CMakeFiles/RealityDxcProbe")
file(WRITE "${probe}.hlsl" "[numthreads(1, 1, 1)] void main() {}\n")
execute_process(
    COMMAND "${REALITY_DXC}" -T cs_6_0 -E main -spirv -Fo "${probe}.spv" "${probe}.hlsl"
    RESULT_VARIABLE probe_result
    OUTPUT_QUIET
    ERROR_VARIABLE probe_error
)
if(NOT probe_result EQUAL 0)
    message(FATAL_ERROR "${REALITY_DXC} cannot generate SPIR-V. Use the dxc of the Vulkan SDK "
        "(set VULKAN_SDK or pass -DREALITY_DXC=<path>).\n${probe_error}")
endif()

# reality_compile_shader(SOURCE <path in Shaders/> PROFILE <cs_6_6|...> ENTRY <function>
#                        [DEFINES <NAME=value>...])
# Writes <build>/Shaders/<path>.<entry>.spv, or <path>.<entry>.<permutation>.spv with DEFINES: the name that
# rendercore::ShaderKey::ToString gives. Includes are resolved from Shaders/.
# Every shader depends on every HLSL file there: coarse, but no include can be missed.
# Including files from outside Shaders/ is not tracked.
function(reality_compile_shader)
    cmake_parse_arguments(PARSE_ARGV 0 arg "" "SOURCE;PROFILE;ENTRY" "DEFINES")
    if(NOT arg_SOURCE OR NOT arg_PROFILE OR NOT arg_ENTRY)
        message(FATAL_ERROR "reality_compile_shader needs SOURCE, PROFILE and ENTRY")
    endif()

    file(GLOB_RECURSE hlsl_files CONFIGURE_DEPENDS
        "${REALITY_SHADER_SOURCE_DIR}/*.hlsl"
        "${REALITY_SHADER_SOURCE_DIR}/*.hlsli")

    cmake_path(REMOVE_EXTENSION arg_SOURCE LAST_ONLY OUTPUT_VARIABLE stem)
    set(source "${REALITY_SHADER_SOURCE_DIR}/${arg_SOURCE}")
    set(define_flags "")
    set(suffixes "")
    set(names "")
    foreach(define IN LISTS arg_DEFINES)
        if(NOT define MATCHES "^([A-Za-z_][A-Za-z0-9_]*)=(0|[1-9][0-9]*)$")
            message(FATAL_ERROR "reality_compile_shader: \"${define}\" is not NAME=<unsigned integer>")
        endif()
        if(CMAKE_MATCH_1 IN_LIST names)
            message(FATAL_ERROR "reality_compile_shader: ${CMAKE_MATCH_1} is defined twice")
        endif()
        list(APPEND names "${CMAKE_MATCH_1}")
        list(APPEND suffixes "${CMAKE_MATCH_1}-${CMAKE_MATCH_2}")
        list(APPEND define_flags -D "${define}")
    endforeach()
    # Byte order of NAME-value is the order of the names, as in rendercore::ShaderPermutation: '-' sorts
    # before any character of an identifier.
    list(SORT suffixes)
    list(PREPEND suffixes "${stem}" "${arg_ENTRY}")
    list(JOIN suffixes "." output_name)

    set(output "${REALITY_SHADER_OUTPUT_DIR}/${output_name}.spv")
    cmake_path(GET output PARENT_PATH output_dir)

    add_custom_command(
        OUTPUT "${output}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${output_dir}"
        COMMAND "${REALITY_DXC}" -T ${arg_PROFILE} -E ${arg_ENTRY}
            -spirv -fspv-target-env=${REALITY_SHADER_TARGET_ENV} -WX
            ${define_flags}
            -I "${REALITY_SHADER_SOURCE_DIR}" -Fo "${output}" "${source}"
        DEPENDS ${hlsl_files} "${REALITY_DXC}"
        COMMENT "Compiling shader ${arg_SOURCE} (${output_name})"
        VERBATIM
    )
    set_property(GLOBAL APPEND PROPERTY REALITY_SHADER_OUTPUTS "${output}")
endfunction()
