# Build-time HLSL to SPIR-V compilation with the shader cooker (Tools/AssetCooker/Private/Shader), which runs
# the dxc and spirv-val of the Vulkan SDK. No target links or includes DXC.
#
#   reality_compile_shader(...)  for each entry point and permutation
#   reality_finish_shaders()     once, after them, in the same directory
#
# It creates the target RealityShaders, and RealityShaderLayouts, which the C++ that fills the structs of a
# shader links to include <ShaderLayouts/<Folder>/<File>.h> (cooker::ShaderLayoutHeader).

set(REALITY_SHADER_SOURCE_DIR "${PROJECT_SOURCE_DIR}/Shaders")
set(REALITY_SHADER_OUTPUT_DIR "${PROJECT_BINARY_DIR}/Shaders")
set(REALITY_SHADER_LAYOUT_DIR "${PROJECT_BINARY_DIR}/ShaderLayouts")
set(REALITY_SHADER_TARGET_ENV vulkan1.3)
# A target or the path of an executable.
if(NOT REALITY_SHADER_COOKER)
    set(REALITY_SHADER_COOKER ShaderCooker)
endif()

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
# rendercore::ShaderKey::ToString gives. Includes are resolved from Shaders/. It is compiled again when the
# source or any file that it includes changes, wherever it is: the cooker lists them in a dependency file.
function(reality_compile_shader)
    cmake_parse_arguments(PARSE_ARGV 0 arg "" "SOURCE;PROFILE;ENTRY" "DEFINES")
    if(NOT arg_SOURCE OR NOT arg_PROFILE OR NOT arg_ENTRY)
        message(FATAL_ERROR "reality_compile_shader needs SOURCE, PROFILE and ENTRY")
    endif()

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
        list(APPEND define_flags --define "${define}")
    endforeach()
    # Byte order of NAME-value is the order of the names, as in rendercore::ShaderPermutation: '-' sorts
    # before any character of an identifier.
    list(SORT suffixes)
    list(PREPEND suffixes "${stem}" "${arg_ENTRY}")
    list(JOIN suffixes "." output_name)

    set(output "${REALITY_SHADER_OUTPUT_DIR}/${output_name}.spv")
    set(dependencies "${PROJECT_BINARY_DIR}/CMakeFiles/RealityShaders/${output_name}.d")

    add_custom_command(
        OUTPUT "${output}"
        COMMAND "${REALITY_SHADER_COOKER}" compile
            --dxc "${REALITY_DXC}" --spirv-val "${REALITY_SPIRV_VAL}" --target-env ${REALITY_SHADER_TARGET_ENV}
            --include "${REALITY_SHADER_SOURCE_DIR}" --source "${source}"
            --profile ${arg_PROFILE} --entry ${arg_ENTRY} ${define_flags}
            --output "${output}" --depfile "${dependencies}"
        DEPENDS "${source}" "${REALITY_SHADER_COOKER}" "${REALITY_DXC}" "${REALITY_SPIRV_VAL}"
        DEPFILE "${dependencies}"
        COMMENT "Compiling shader ${arg_SOURCE} (${output_name})"
        VERBATIM
    )
    set_property(GLOBAL APPEND PROPERTY REALITY_SHADER_OUTPUTS "${output}")
    set_property(GLOBAL APPEND PROPERTY REALITY_SHADER_NAMES "${stem}")
    set_property(GLOBAL APPEND PROPERTY "REALITY_SHADER_OUTPUTS_OF_${stem}" "${output}")
endfunction()

# The header of the layouts of each HLSL file, from all its entry points, and the targets.
function(reality_finish_shaders)
    get_property(outputs GLOBAL PROPERTY REALITY_SHADER_OUTPUTS)
    get_property(names GLOBAL PROPERTY REALITY_SHADER_NAMES)
    list(REMOVE_DUPLICATES names)
    set(stamps "")
    foreach(name IN LISTS names)
        get_property(shaders GLOBAL PROPERTY "REALITY_SHADER_OUTPUTS_OF_${name}")
        set(header "${REALITY_SHADER_LAYOUT_DIR}/ShaderLayouts/${name}.h")
        set(stamp "${PROJECT_BINARY_DIR}/CMakeFiles/RealityShaders/${name}.layout.stamp")
        add_custom_command(
            OUTPUT "${stamp}"
            BYPRODUCTS "${header}"
            COMMAND "${REALITY_SHADER_COOKER}" layouts
                --spirv-val "${REALITY_SPIRV_VAL}" --target-env ${REALITY_SHADER_TARGET_ENV}
                --name "${name}" --header "${header}" --stamp "${stamp}" ${shaders}
            DEPENDS ${shaders} "${REALITY_SHADER_COOKER}" "${REALITY_SPIRV_VAL}"
            COMMENT "Reading the shader layouts of ${name}.hlsl"
            VERBATIM
        )
        list(APPEND stamps "${stamp}")
    endforeach()
    add_custom_target(RealityShaders ALL DEPENDS ${outputs} ${stamps})

    add_library(RealityShaderLayouts INTERFACE)
    target_include_directories(RealityShaderLayouts INTERFACE "${REALITY_SHADER_LAYOUT_DIR}")
    add_dependencies(RealityShaderLayouts RealityShaders)
endfunction()
