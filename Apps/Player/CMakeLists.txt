# The deployed game (docs/architecture/projects.md). Only runtime modules, without Dear ImGui of its own; no module may
# depend on it (cmake/RealityLayers.cmake).
add_executable(Player
    Private/Main.cpp
    Private/PlayerApplication.cpp
    Private/PlayerPaths.cpp
)
target_include_directories(Player PRIVATE Private)
target_compile_definitions(Player PRIVATE REALITY_PLAYER_PLATFORM="${REALITY_HOST_PLATFORM}")
target_compile_features(Player PRIVATE cxx_std_20)
reality_target_defaults(Player)
reality_link_layers(Player)

# The shaders that Player reads (none of Dear ImGui nor of the tests), next to it and in its package.
set(player_shaders Core_PBR Core_UI Culling Environment ForwardPlus GBuffer Gizmos HZB Lighting Material Meshlets Outline
    RayTracing Shadows Startup Tonemap)

# Next to the executable: the shaders and the profiles of the engine.
set(player_copies "")
foreach(folder IN LISTS player_shaders)
    list(APPEND player_copies COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${REALITY_SHADER_OUTPUT_DIR}/${folder}" "$<TARGET_FILE_DIR:Player>/Shaders/${folder}")
endforeach()
add_custom_target(PlayerData
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "$<TARGET_FILE_DIR:Player>/Shaders" "$<TARGET_FILE_DIR:Player>/Config"
    ${player_copies}
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${PROJECT_SOURCE_DIR}/Config/Scalability.ini"
        "$<TARGET_FILE_DIR:Player>/Config"
    VERBATIM
)
add_dependencies(PlayerData RealityShaders)

# The sample project as the deployed game in Game/, so that Player starts without arguments, also in Shipping.
set(project_dir "${PROJECT_SOURCE_DIR}/Projects/Sandbox")
set(game_settings "${project_dir}/ProjectSettings/Engine.ini")
foreach(optional Scalability.ini Layers.ini)
    if(EXISTS "${project_dir}/ProjectSettings/${optional}")
        list(APPEND game_settings "${project_dir}/ProjectSettings/${optional}")
    endif()
endforeach()
add_custom_target(PlayerGame
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:Player>/Game/ProjectSettings"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${project_dir}/Project.rproject"
        "$<TARGET_FILE_DIR:Player>/Game"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${game_settings} "$<TARGET_FILE_DIR:Player>/Game/ProjectSettings"
    VERBATIM
)
add_dependencies(PlayerData PlayerGame)
if(TARGET SandboxCook)
    get_property(cooked_dir GLOBAL PROPERTY REALITY_PROJECT_Sandbox_COOKED)
    add_custom_target(PlayerAssets
        COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${cooked_dir}" "$<TARGET_FILE_DIR:Player>/Game/Cooked"
        VERBATIM
    )
    add_dependencies(PlayerAssets SandboxCook)
    add_dependencies(PlayerData PlayerAssets)
endif()
add_dependencies(Player PlayerData)

# What an export distributes (docs/architecture/export.md). Only from a Shipping build.
if(REALITY_SHIPPING)
    if(MSVC)
        # Without a console window, with the same main().
        target_link_options(Player PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
    elseif(APPLE)
        set_target_properties(Player PROPERTIES INSTALL_RPATH "@executable_path/../Frameworks")
    else()
        # Only the system libraries of the target machine are needed, besides a glibc that is not older.
        target_link_options(Player PRIVATE -static-libstdc++ -static-libgcc)
    endif()
    reality_add_player_package(${player_shaders})
endif()
if(TARGET AssetCookerCli)
    reality_generate_players_ini(AssetCookerCli)
endif()
