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
