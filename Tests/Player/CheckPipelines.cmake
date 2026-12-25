# The deployed game never creates a pipeline during a frame and compiles only what changed (E.29e). Runs Player several
# times with a pipeline cache of its own, and reads what it logs.
#   cmake -DPLAYER=... -DDIRECTORY=... -P CheckPipelines.cmake
file(REMOVE_RECURSE "${DIRECTORY}")

# run(<name> <cvar...>): the counters of the run in run_compiled, run_known, run_pending and run_banned.
function(run name)
    set(arguments "")
    foreach(cvar IN LISTS ARGN)
        list(APPEND arguments --cvar "${cvar}")
    endforeach()
    execute_process(
        COMMAND "${PLAYER}" --cvar sys.Player.ExitAfterFrames=180 --cvar r.Device.Validation=2
            --cvar sys.Player.RequireScene=true --cvar "sys.Player.PipelineCacheDirectory=${DIRECTORY}" ${arguments}
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors)
    string(APPEND output "${errors}")
    if(result EQUAL 77)
        message("No window system or GPU: skipped")
        set(run_skipped TRUE PARENT_SCOPE)
        return()
    endif()
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "${name}: Player failed (${result})\n${output}")
    endif()
    if(NOT output MATCHES "Pipelines: ([0-9]+) compiled and ([0-9]+) from the cache, ([0-9]+) still pending; [0-9]+ created by the driver, ([0-9]+) in a frame")
        message(FATAL_ERROR "${name}: no counters of the pipelines\n${output}")
    endif()
    set(run_compiled "${CMAKE_MATCH_1}" PARENT_SCOPE)
    set(run_known "${CMAKE_MATCH_2}" PARENT_SCOPE)
    set(run_pending "${CMAKE_MATCH_3}" PARENT_SCOPE)
    set(run_banned "${CMAKE_MATCH_4}" PARENT_SCOPE)
    set(run_output "${output}" PARENT_SCOPE)
    message("${name}: ${CMAKE_MATCH_0}")
endfunction()

function(expect_counters name)
    if(NOT (${ARGN}))
        list(JOIN ARGN " " condition)
        message(FATAL_ERROR "${name}: not true: ${condition}\n${run_output}")
    endif()
endfunction()

function(expect_log name pattern)
    if(NOT run_output MATCHES "${pattern}")
        message(FATAL_ERROR "${name}: not in the log: ${pattern}\n${run_output}")
    endif()
endfunction()

# A first run of a computer: everything is compiled before the game, and nothing in a frame.
run("First run" r.Pipelines.CreationMode=0)
if(run_skipped)
    return()
endif()
expect_counters("First run" run_banned EQUAL 0 AND run_compiled GREATER 0 AND run_known EQUAL 0 AND run_pending EQUAL 0)
expect_log("First run" "Start: waited [0-9]+ ms for the pipelines, [0-9]+ compiled and 0 from the cache, 0 still pending")
set(total "${run_compiled}")

run("Second run" r.Pipelines.CreationMode=0)
expect_counters("Second run" run_banned EQUAL 0 AND run_compiled EQUAL 0 AND run_known EQUAL ${total})
expect_log("Second run" "the startup screen was not shown")

run("New driver" r.Pipelines.CreationMode=0 r.PipelineCache.SimulatedDriverVersion=1)
expect_counters("New driver" run_banned EQUAL 0 AND run_compiled EQUAL ${total} AND run_known EQUAL 0)

run("Same new driver" r.Pipelines.CreationMode=0 r.PipelineCache.SimulatedDriverVersion=1)
expect_counters("Same new driver" run_banned EQUAL 0 AND run_compiled EQUAL 0)

# In the background, from nothing: the game starts with less and compiles the rest while it runs.
run("Background" r.Pipelines.CreationMode=1 r.PipelineCache.SimulatedDriverVersion=2)
expect_counters("Background" run_banned EQUAL 0 AND run_compiled GREATER 0 AND run_known EQUAL 0)
