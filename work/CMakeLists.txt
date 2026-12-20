cmake_minimum_required(VERSION 3.28)
project(Prism5Development LANGUAGES CXX)

include(CTest)
# The private launchers and the Classic provider pin use this layout.
set(CMAKE_INSTALL_LIBDIR lib)
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/scratch")
option(PRISM_BUILD_CLASSIC "Build the Classic engine" ON)
option(PRISM_BUILD_M3E "Build the Material 3 Expressive C++20 engine" ON)
option(PRISM_BUILD_RMCC "Build the independent RMCC engine" ON)

if(PRISM_BUILD_M3E)
    add_subdirectory(dev/m3e m3e)
    add_subdirectory(dev/rmcc rmcc)
endif()

if(PRISM_BUILD_CLASSIC)
    add_subdirectory(dev/classic classic)
    # Bind the private package evidence to the exact Classic archive it contains.
    install(CODE [[
        file(SHA256 "$<TARGET_FILE:monet_engine>" provider_sha)
        file(WRITE "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/monet-engine.sha256" "${provider_sha}\n")
    ]] COMPONENT core)
    if(BUILD_TESTING)
        get_property(classic_tests DIRECTORY dev/classic PROPERTY TESTS)
        set_property(TEST ${classic_tests} DIRECTORY dev/classic PROPERTY LABELS classic)
        find_package(Python3 REQUIRED COMPONENTS Interpreter)
        set(replay_sources "${CMAKE_CURRENT_SOURCE_DIR}/../tests/classic-replay")
        add_executable(prism_classic_replay "${replay_sources}/replay.cpp")
        add_executable(prism_classic_edges "${replay_sources}/edges.cpp")
        target_link_libraries(prism_classic_replay PRIVATE Monet::Engine)
        target_link_libraries(prism_classic_edges PRIVATE Monet::Engine)
        add_test(NAME classic.edges COMMAND prism_classic_edges)
        add_test(NAME classic.golden
            COMMAND "${Python3_EXECUTABLE}" -IB -c
                "import pathlib, subprocess, sys; actual = subprocess.check_output([sys.argv[1]], input=pathlib.Path(sys.argv[2]).read_bytes()); expected = pathlib.Path(sys.argv[3]).read_bytes(); sys.exit(0 if actual == expected else 'Classic public replay differs from golden')"
                "$<TARGET_FILE:prism_classic_replay>"
                "${replay_sources}/inputs.txt" "${replay_sources}/expected-public.txt")
        set_tests_properties(classic.edges classic.golden PROPERTIES LABELS "classic;replay")
    endif()
endif()

if(PRISM_BUILD_RMCC)
    add_subdirectory(dev/material material)
    if(BUILD_TESTING)
        set_property(TEST core DIRECTORY dev/material PROPERTY LABELS rmcc)
    endif()
endif()

option(PRISM_BUILD_SEED "Build the offline PRISM Seed application" ${PRISM_BUILD_M3E})
if(PRISM_BUILD_SEED)
    if(NOT TARGET PRISM::m3e)
        message(FATAL_ERROR "PRISM Seed requires PRISM::m3e")
    endif()
    add_subdirectory(dev/seed seed)
endif()

option(PRISM_BUILD_KDE "Build the integrated KDE components" ON)
if(PRISM_BUILD_KDE)
    if(NOT TARGET Monet::Engine)
        message(FATAL_ERROR "The integrated KDE components require Classic")
    endif()
    add_subdirectory(dev/wallpaper wallpaper)
    add_subdirectory(dev/bridge bridge)
    add_subdirectory(dev/controller controller)
    install(PROGRAMS dev/auto-follow/prism-kde-auto-follow DESTINATION bin)
    install(FILES dev/auto-follow/autofollow.py DESTINATION lib/prism-kde-auto-follow)
    install(FILES dev/auto-follow/LICENSE-STATUS.txt DESTINATION share/licenses/prism-kde-auto-follow)

    if(BUILD_TESTING)
        set(offline_environment
            "TMPDIR=${CMAKE_BINARY_DIR}/scratch"
            "QT_QPA_PLATFORM=offscreen"
            "DBUS_SESSION_BUS_ADDRESS=unix:path=${CMAKE_BINARY_DIR}/no-session-bus"
            "DBUS_SYSTEM_BUS_ADDRESS=unix:path=${CMAKE_BINARY_DIR}/no-system-bus")
        get_property(adapter_tests DIRECTORY dev/wallpaper/upstream/adapters/kde PROPERTY TESTS)
        get_property(controller_tests DIRECTORY dev/controller PROPERTY TESTS)
        set_property(TEST ${adapter_tests} DIRECTORY dev/wallpaper/upstream/adapters/kde PROPERTY ENVIRONMENT "${offline_environment}")
        if(controller_tests)
            set_property(TEST ${controller_tests} DIRECTORY dev/controller PROPERTY ENVIRONMENT "${offline_environment}")
        endif()
        find_package(Python3 REQUIRED COMPONENTS Interpreter)
        add_test(NAME prism.package COMMAND "${CMAKE_CPACK_COMMAND}"
            --config "${CMAKE_BINARY_DIR}/CPackConfig.cmake" -B "${CMAKE_BINARY_DIR}/package")
        set_tests_properties(prism.package PROPERTIES FIXTURES_SETUP prism_package LABELS packaging ENVIRONMENT "${offline_environment}")
        add_test(NAME prism.kde_offline COMMAND "${Python3_EXECUTABLE}" -IB
            "${CMAKE_CURRENT_SOURCE_DIR}/../tests/prism5-development.py" "${CMAKE_BINARY_DIR}")
        set_tests_properties(prism.kde_offline PROPERTIES FIXTURES_REQUIRED prism_package LABELS "kde-offline;receipt;authority")
    endif()
endif()

option(PRISM_BUILD_TRANSLATOR "Build the standalone R6a Translator" OFF)
if(PRISM_BUILD_TRANSLATOR)
    add_subdirectory(dev/bridge/translator translator)
endif()

option(PRISM_BUILD_LIVE "Build the PRISM Monet Live controller" OFF)
if(PRISM_BUILD_LIVE)
    add_subdirectory(dev/live live)
endif()

set(CPACK_GENERATOR TGZ)
set(CPACK_PACKAGE_NAME prism-5-development)
set(CPACK_PACKAGE_VERSION 5.1.0-dev)
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
set(CPACK_PACKAGE_FILE_NAME prism-5-development-5.1.0-dev)
include(CPack)
