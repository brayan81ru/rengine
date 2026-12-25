# The Player package that "AssetCooker --export" copies (docs/architecture/export.md, PlayerPackageFile).
#
# Included, it defines reality_add_player_package(), which the Shipping build of Apps/Player calls. Run with -P, it
# writes Player.ini for the files that were installed in <PACKAGE>/Files.

if(CMAKE_SCRIPT_MODE_FILE)
    file(GLOB_RECURSE files RELATIVE "${PACKAGE}/Files" LIST_DIRECTORIES false "${PACKAGE}/Files/*")
    list(SORT files)
    set(text "[Player]\nFormatVersion = 1\nPlatform = ${PLATFORM}\nConfiguration = Shipping\n")
    string(APPEND text "EngineVersion = ${VERSION}\nFolderSuffix = ${FOLDER_SUFFIX}\nExecutable = ${EXECUTABLE}\n")
    string(APPEND text "DataDirectory = ${DATA_DIRECTORY}\nNameTemplate = ${NAME_TEMPLATE}\n[Files]\n")
    foreach(file IN LISTS files)
        file(SIZE "${PACKAGE}/Files/${file}" size)
        string(APPEND text "${file} = ${size}\n")
    endforeach()
    file(WRITE "${PACKAGE}/Player.ini" "${text}")
    return()
endif()

set(REALITY_PLAYER_PACKAGE_SCRIPT "${CMAKE_CURRENT_LIST_FILE}")

# The licenses of what Player links, besides those that third_party/NOTICES.md has.
set(REALITY_PLAYER_PORTS entt glfw3 glm imgui spirv-reflect vulkan-headers)

# reality_add_player_package(<shader folders>...): the target PlayerPackage, in <build>/PlayerPackage.
function(reality_add_player_package)
    set(package "${PROJECT_BINARY_DIR}/PlayerPackage")
    set(binary_dir ".")
    set(data_dir ".")
    set(folder_suffix "")
    set(executable "Player${CMAKE_EXECUTABLE_SUFFIX}")
    set(data_directory "")
    set(name_template "")
    if(APPLE)
        set(binary_dir "Contents/MacOS")
        set(data_dir "Contents/Resources")
        set(folder_suffix ".app")
        set(executable "Contents/MacOS/Player")
        set(data_directory "Contents/Resources")
        set(name_template "Contents/Info.plist")
    endif()

    install(TARGETS Player RUNTIME DESTINATION "${binary_dir}" COMPONENT Player)
    foreach(folder IN LISTS ARGN)
        install(DIRECTORY "${REALITY_SHADER_OUTPUT_DIR}/${folder}" DESTINATION "${data_dir}/Shaders" COMPONENT Player
            FILES_MATCHING PATTERN "*.spv")
    endforeach()
    install(FILES "${PROJECT_SOURCE_DIR}/Config/Scalability.ini" DESTINATION "${data_dir}/Config" COMPONENT Player)
    install(FILES "${PROJECT_SOURCE_DIR}/third_party/NOTICES.md" DESTINATION "${data_dir}/Licenses" COMPONENT Player)
    foreach(port IN LISTS REALITY_PLAYER_PORTS)
        install(FILES "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/${port}/copyright"
            DESTINATION "${data_dir}/Licenses" RENAME "${port}.txt" COMPONENT Player)
    endforeach()

    if(MSVC)
        # Next to the executable, so that the game does not need the redistributable installed. The UCRT is of the system.
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
        include(InstallRequiredSystemLibraries)
        foreach(library IN LISTS CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
            cmake_path(GET library FILENAME name)
            string(TOLOWER "${name}" name)
            if(name MATCHES "^(msvcp140|vcruntime140|vcruntime140_1)[.]dll$")
                install(PROGRAMS "${library}" DESTINATION "${binary_dir}" COMPONENT Player)
            endif()
        endforeach()
    endif()

    if(APPLE)
        # The layout of LunarG for bundles: the loader looks for the drivers in Contents/Resources/vulkan/icd.d.
        # Not verified on a Mac yet.
        install(FILES "${PROJECT_SOURCE_DIR}/Apps/Player/Info.plist" DESTINATION Contents COMPONENT Player)
        foreach(library IN ITEMS libvulkan.1.dylib libMoltenVK.dylib)
            find_file(REALITY_${library} NAMES ${library} HINTS "$ENV{VULKAN_SDK}/lib" NO_CMAKE_FIND_ROOT_PATH)
            if(REALITY_${library})
                # The file, not the link that the SDK has.
                file(REAL_PATH "${REALITY_${library}}" real)
                install(PROGRAMS "${real}" DESTINATION Contents/Frameworks RENAME ${library} COMPONENT Player)
            else()
                message(WARNING "${library} not found: the Player package of macOS will not run without the Vulkan SDK")
            endif()
        endforeach()
        set(icd "${PROJECT_BINARY_DIR}/CMakeFiles/MoltenVK_icd.json")
        file(WRITE "${icd}" "{\"file_format_version\": \"1.0.0\", \"ICD\": {\"library_path\": "
            "\"../../../Frameworks/libMoltenVK.dylib\", \"api_version\": \"1.3.0\", \"is_portability_driver\": true}}\n")
        install(FILES "${icd}" DESTINATION Contents/Resources/vulkan/icd.d COMPONENT Player)
    endif()

    add_custom_target(PlayerPackage
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${package}"
        COMMAND "${CMAKE_COMMAND}" --install "${PROJECT_BINARY_DIR}" --config $<CONFIG> --component Player
            --prefix "${package}/Files"
        COMMAND "${CMAKE_COMMAND}" "-DPACKAGE=${package}" "-DPLATFORM=${REALITY_HOST_PLATFORM}"
            "-DVERSION=${PROJECT_VERSION}" "-DFOLDER_SUFFIX=${folder_suffix}" "-DEXECUTABLE=${executable}"
            "-DDATA_DIRECTORY=${data_directory}" "-DNAME_TEMPLATE=${name_template}"
            -P "${REALITY_PLAYER_PACKAGE_SCRIPT}"
        VERBATIM
    )
    add_dependencies(PlayerPackage Player RealityShaders)
endfunction()

# reality_generate_players_ini(<target>): Players.ini next to the target, which names the package of the Shipping preset
# of this machine (PlayerPackageLocator), built or not.
function(reality_generate_players_ini target)
    set(package "${PROJECT_BINARY_DIR}/PlayerPackage")
    if(NOT REALITY_SHIPPING)
        set(package "${PROJECT_BINARY_DIR}/../${REALITY_HOST_PLATFORM}-shipping/PlayerPackage")
        cmake_path(NORMAL_PATH package)
    endif()
    file(GENERATE OUTPUT "$<TARGET_FILE_DIR:${target}>/Players.ini"
        CONTENT "[Players]\n${REALITY_HOST_PLATFORM} = ${package}\n")
endfunction()
