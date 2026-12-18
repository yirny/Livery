cmake_minimum_required(VERSION 3.21)

project(
    livery
    VERSION 1.3.1
    DESCRIPTION "Livery - Outfit Manager"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PLUGIN_TESTS_ONLY "Build unit tests instead of the plugin" OFF)

if(PLUGIN_TESTS_ONLY)

    find_package(Catch2 3 CONFIG REQUIRED)

    include(CTest)
    include(Catch)

    # The situations.json and groups.json rules (src/SituationTable.h, src/GroupTable.h) parse and write JSON.
    find_package(nlohmann_json CONFIG REQUIRED)

    add_executable(${PROJECT_NAME}Tests test/CollectionIconTests.cpp test/CorpseLootListTests.cpp test/ExampleTests.cpp test/GroupMergeTests.cpp test/GroupRulesTests.cpp test/GroupTableTests.cpp
                                        test/OutfitBrowserTests.cpp test/OutfitRowsTests.cpp test/PieceFileTests.cpp
                                        test/RegionClimateTests.cpp test/SituationStoreTests.cpp test/StorageRulesTests.cpp
                                        test/StorageBrowserTests.cpp test/StringsTests.cpp test/TargetOrderTests.cpp test/VariationRulesTests.cpp
                                        src/OutfitBrowser.cpp
                                        src/StorageBrowser.cpp)

    # CaptureWindow.h takes FreeCamera::ViewInput from sarrai-common (header only, no build of it here).
    target_include_directories(${PROJECT_NAME}Tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
                                                            "${CMAKE_CURRENT_SOURCE_DIR}/lib/sarrai-common/include")

    target_link_libraries(${PROJECT_NAME}Tests PRIVATE Catch2::Catch2WithMain nlohmann_json::nlohmann_json)

    # The translation tests read Data/Interface/Translations and rewrite Livery_ENGLISH.txt there.
    target_compile_definitions(${PROJECT_NAME}Tests PRIVATE LIVERY_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

    catch_discover_tests(${PROJECT_NAME}Tests)

else()

    # Fail fast with an actionable message if the submodule wasn't checked out.
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/lib/commonlibsse-ng/CMakeLists.txt")
        message(FATAL_ERROR "lib/commonlibsse-ng is not checked out. Clone with --recurse-submodules, "
                            "or run: git submodule update --init --recursive")
    endif()
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/lib/sarrai-common/CMakeLists.txt")
        message(FATAL_ERROR "lib/sarrai-common is not checked out. Run: "
                            "git -c protocol.file.allow=always submodule update --init lib/sarrai-common")
    endif()

    # Dependencies

    find_package(spdlog CONFIG REQUIRED)
    # directxtk must be found before add_commonlibsse_plugin (CommonLibSSE-NG links
    # Microsoft::DirectXTK transitively).
    find_package(directxtk CONFIG REQUIRED)
    # Dear ImGui with the Win32 + DX11 backends, drawn by sarrai-common's overlay (lib/sarrai-common).
    find_package(imgui CONFIG REQUIRED)
    # Reads and writes the outfit library, outfits.json (src/Library.cpp), situations.json
    # (src/SituationStore.cpp) and groups.json (src/GroupStore.cpp).
    find_package(nlohmann_json CONFIG REQUIRED)
    # rapidcsv must be in vcpkg.json (CommonLibSSE-NG unconditionally adds it as an include dir)

    # CommonLibSSE-NG

    set(ENABLE_SKYRIM_SE
        ON
        CACHE BOOL "" FORCE)
    set(ENABLE_SKYRIM_AE
        ON
        CACHE BOOL "" FORCE)
    set(ENABLE_SKYRIM_VR
        ON
        CACHE BOOL "" FORCE)
    set(BUILD_TESTS
        OFF
        CACHE BOOL "" FORCE)
    set(SKSE_SUPPORT_XBYAK
        OFF
        CACHE BOOL "" FORCE)

    # With SE, AE, and VR all enabled, Prebuilt.cmake fetches a prebuilt CommonLibSSE.lib on
    # GITHUB_ACTIONS. That artifact is MSVC-only and cannot link with the clang-cl cross toolchain.
    # COMMONLIB_PREBUILT=OFF does not stop the fetch, so the env var is unset for this call only.
    set(_github_actions "$ENV{GITHUB_ACTIONS}")
    unset(ENV{GITHUB_ACTIONS})
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/lib/commonlibsse-ng" "${CMAKE_CURRENT_BINARY_DIR}/commonlibsse-ng"
                     EXCLUDE_FROM_ALL)
    set(ENV{GITHUB_ACTIONS} "${_github_actions}")

    include("${CMAKE_CURRENT_SOURCE_DIR}/lib/commonlibsse-ng/cmake/CommonLibSSE.cmake")

    # sarrai-common: the overlay, window skins and free camera shared with the user's other
    # plugins. Needs the CommonLibSSE::CommonLibSSE target, so it comes after CommonLibSSE-NG.
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/lib/sarrai-common" "${CMAKE_CURRENT_BINARY_DIR}/sarrai-common")

    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/src")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.rc.in" "${CMAKE_CURRENT_BINARY_DIR}/src/version.rc" @ONLY)

    # Plugin — auto-generates SKSEPlugin_Version; Plugin.cpp only needs SKSEPlugin_Load
    add_commonlibsse_plugin(
        ${PROJECT_NAME}
        NAME
        "livery"
        AUTHOR
        "LocalDeveloper"
        SOURCES
        src/Assignments.cpp
        src/BipedDump.cpp
        src/CaptureWindow.cpp
        src/ChestPages.cpp
        src/Chests.cpp
        src/ConditionParts.cpp
        src/CorpseLootList.cpp
        src/Dressing.cpp
        src/FormPicker.cpp
        src/GroupEditor.cpp
        src/GroupMembers.cpp
        src/GroupPages.cpp
        src/GroupStore.cpp
        src/ItemDropdown.cpp
        src/Library.cpp
        src/MovementHold.cpp
        src/NpcReaction.cpp
        src/OutfitBrowser.cpp
        src/OutfitPages.cpp
        src/OutfitPreview.cpp
        src/OwnOutfitGuard.cpp
        src/PieceFile.cpp
        src/PieceIcons.cpp
        src/Plugin.cpp
        src/SceneMods.cpp
        src/Settings.cpp
        src/SituationPage.cpp
        src/SituationStore.cpp
        src/Situations.cpp
        src/Storage.cpp
        src/StorageBrowser.cpp
        src/StoragePages.cpp
        src/Strings.cpp
        src/TradeFilter.cpp
        src/VariationTest.cpp
        src/VariationWords.cpp
        "${CMAKE_CURRENT_BINARY_DIR}/src/version.rc"
        USE_ADDRESS_LIBRARY)

    source_group("Resources" FILES "${CMAKE_CURRENT_BINARY_DIR}/src/version.rc")

    # BuildInfo.h: the version and git state of this build, logged at load (src/Plugin.cpp).
    # Runs on every build; the header changes only with the git state.
    add_custom_target(
        build_info
        COMMAND
            "${CMAKE_COMMAND}" "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/src/BuildInfo.h" "-DVERSION=${PROJECT_VERSION}"
            "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/BuildInfo.cmake"
        BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/src/BuildInfo.h"
        COMMENT "Writing BuildInfo.h"
        VERBATIM)
    add_dependencies(${PROJECT_NAME} build_info)

    # cmake_llvm_rc preprocesses RC files using the target's INCLUDE_DIRECTORIES, not CMAKE_C_FLAGS.
    # The xwin SDK paths are in CMAKE_C_FLAGS_INIT as /imsvc flags and are invisible to cmake_llvm_rc,
    # so we add them explicitly here for the RC compiler to find winres.h.
    if(DEFINED XWIN_DIR)
        target_include_directories(
            ${PROJECT_NAME} SYSTEM PRIVATE "$<$<COMPILE_LANGUAGE:RC>:${XWIN_DIR}/sdk/include/um>"
                                           "$<$<COMPILE_LANGUAGE:RC>:${XWIN_DIR}/sdk/include/shared>")
    endif()

    target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)

    # The overlay, skins and free camera; it brings imgui and the system libraries its backends need.
    target_link_libraries(${PROJECT_NAME} PRIVATE sarrai-common)
    target_link_libraries(${PROJECT_NAME} PRIVATE nlohmann_json::nlohmann_json)

    target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
                                                       "${CMAKE_CURRENT_BINARY_DIR}/src")

    # SKSE Menu Framework API header, vendored unmodified (optional at runtime; see src/Settings.cpp).
    target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/lib/extern/SKSEMenuFramework")

    set_target_properties(
        ${PROJECT_NAME}
        PROPERTIES OUTPUT_NAME livery
                   PREFIX ""
                   SUFFIX ".dll")

    # Compiler/linker flags: /Zi emits PDB in all configs; Release gets full optimization + /DEBUG:FULL
    if(MSVC)
        target_compile_options(${PROJECT_NAME} PRIVATE /Zi "$<$<CONFIG:Release>:/Zc:inline;/JMC->")
        target_link_options(${PROJECT_NAME} PRIVATE "$<$<CONFIG:Debug>:/INCREMENTAL;/OPT:NOREF;/OPT:NOICF>"
                            "$<$<CONFIG:Release>:/INCREMENTAL:NO;/OPT:REF;/OPT:ICF;/DEBUG:FULL>")
    endif()

    # LTO/IPO — guarded: unconditionally setting IPO causes a fatal error on toolchains that don't support it
    include(CheckIPOSupported)
    check_ipo_supported(RESULT _ipo_supported OUTPUT _ipo_output)
    if(_ipo_supported)
        set_target_properties(${PROJECT_NAME} PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
    else()
        message(VERBOSE "IPO not supported: ${_ipo_output}")
    endif()

    # Deploy: copies DLL + PDB to SKYRIM_MODS_FOLDER, SKYRIM_FOLDER/Data, or build/deploy/ as fallback

    if(DEFINED ENV{SKYRIM_MODS_FOLDER} AND IS_DIRECTORY "$ENV{SKYRIM_MODS_FOLDER}")
        set(_default_deploy "$ENV{SKYRIM_MODS_FOLDER}/${PROJECT_NAME}")
    elseif(DEFINED ENV{SKYRIM_FOLDER} AND IS_DIRECTORY "$ENV{SKYRIM_FOLDER}/Data")
        set(_default_deploy "$ENV{SKYRIM_FOLDER}/Data")
    else()
        set(_default_deploy "${CMAKE_BINARY_DIR}/deploy/${PROJECT_NAME}")
    endif()

    set(DEPLOY_DIR_OVERRIDE
        ""
        CACHE
            PATH
            "Override deploy destination (leave empty to derive from SKYRIM_MODS_FOLDER or SKYRIM_FOLDER in the environment, optionally sourced from .env)"
    )

    # DEPLOY_DIR was previously written to the cache by the project and is no longer supported.
    # Clear it so stale cached values don't shadow the env-derived path. Users who want a
    # fixed deploy path should use -DDEPLOY_DIR_OVERRIDE=... instead.
    if(DEFINED CACHE{DEPLOY_DIR})
        message(WARNING "DEPLOY_DIR is no longer a cache variable and has been removed. "
                        "To pin a fixed deploy path, set -DDEPLOY_DIR_OVERRIDE=... instead.")
        unset(DEPLOY_DIR CACHE)
    endif()

    # Always recompute so environment changes take effect on every configure.
    # DEPLOY_DIR_OVERRIDE (if set) wins over the env-derived default.
    unset(DEPLOY_DIR CACHE)
    if(NOT DEPLOY_DIR_OVERRIDE STREQUAL "")
        set(DEPLOY_DIR "${DEPLOY_DIR_OVERRIDE}")
    else()
        set(DEPLOY_DIR "${_default_deploy}")
    endif()

    install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION "${DEPLOY_DIR}/SKSE/Plugins")

    install(
        FILES "$<TARGET_PDB_FILE:${PROJECT_NAME}>"
        DESTINATION "${DEPLOY_DIR}/SKSE/Plugins"
        OPTIONAL)

    # No INI is deployed: the plugin creates Livery.ini with defaults on
    # first start and adds missing keys afterwards, so the player's settings survive updates.

    # The piece icons, the corpse loot exceptions (CorpseLoot/Livery.json), and sarrai-common's
    # skin fonts (with their OFL licences) and textures. The palettes are not installed: the plugin writes those missing on start (sarrai-common's
    # Palettes, called from src/Settings.cpp), so a deploy never overwrites the player's edits.
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/Data/SKSE/Plugins/Livery"
            DESTINATION "${DEPLOY_DIR}/SKSE/Plugins")
    sarrai_install_assets("${DEPLOY_DIR}/SKSE/Plugins/Livery")

    # The translations of Livery's texts (src/Strings.cpp reads Livery_<language>.txt).
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/Data/Interface" DESTINATION "${DEPLOY_DIR}")

    # `cmake --build --preset deploy`  (or  cmake --workflow --preset deploy)
    add_custom_target(
        deploy
        COMMAND "${CMAKE_COMMAND}" --install "${CMAKE_BINARY_DIR}"
        DEPENDS ${PROJECT_NAME}
        COMMENT "Deploying to ${DEPLOY_DIR}/SKSE/Plugins")

endif() # PLUGIN_TESTS_ONLY
