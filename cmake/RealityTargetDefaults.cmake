# Links a module to the internal modules allowed by RealityLayers.cmake.
function(reality_link_layers target)
    if(REALITY_DEPS_${target})
        target_link_libraries(${target} PUBLIC ${REALITY_DEPS_${target}})
    endif()
endfunction()

# Build settings for first-party targets only. Third-party targets must not call this.
function(reality_target_defaults target)
    set_target_properties(${target} PROPERTIES COMPILE_WARNING_AS_ERROR ON)

    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
        # Librarian and linker warnings are errors too.
        set_property(TARGET ${target} APPEND PROPERTY STATIC_LIBRARY_OPTIONS /WX)
        target_link_options(${target} PRIVATE /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
    endif()
endfunction()
