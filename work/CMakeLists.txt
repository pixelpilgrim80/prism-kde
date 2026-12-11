cmake_minimum_required(VERSION 3.28)
project(Prism5Development LANGUAGES CXX)

include(CTest)
option(PRISM_BUILD_CLASSIC "Build the Classic engine" ON)
option(PRISM_BUILD_RMCC "Build the independent RMCC engine" ON)

if(PRISM_BUILD_CLASSIC)
    # The sealed Core CMakeLists defaults to ON even in the core-only source set.
    # Seed the developer cache without overriding an explicit caller choice.
    foreach(adapter IN ITEMS KDE WALLPAPER)
        string(TOLOWER "${adapter}" adapter_dir)
        set(adapter_option "MONET_BUILD_${adapter}_ADAPTER")
        set(available OFF)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/classic/adapters/${adapter_dir}/CMakeLists.txt")
            set(available ON)
        endif()
        option(${adapter_option} "Build the ${adapter} adapter if present" "${available}")
        if(${adapter_option} AND NOT available)
            message(FATAL_ERROR "${adapter_option} requires classic/adapters/${adapter_dir}/CMakeLists.txt")
        endif()
    endforeach()
    if(MONET_BUILD_WALLPAPER_ADAPTER AND NOT MONET_BUILD_KDE_ADAPTER)
        message(FATAL_ERROR "The Wallpaper adapter requires the KDE adapter")
    endif()

    add_subdirectory(classic)
    if(BUILD_TESTING)
        get_property(classic_tests DIRECTORY classic PROPERTY TESTS)
        set_property(TEST ${classic_tests} DIRECTORY classic PROPERTY LABELS classic)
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
    add_subdirectory(material)
    if(BUILD_TESTING)
        set_property(TEST core DIRECTORY material PROPERTY LABELS rmcc)
    endif()
endif()

# Optional: consume the two separately packaged native executables built in
# bridge/ and wallpaper/ below an existing private build root with scratch/.
set(PRISM_OFFLINE_TOOLS_DIR "" CACHE PATH "Private build root for the offline KDE candidate tests")
if(BUILD_TESTING AND PRISM_OFFLINE_TOOLS_DIR)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME prism.kde_offline
        COMMAND "${Python3_EXECUTABLE}" -IB
            "${CMAKE_CURRENT_SOURCE_DIR}/../tests/prism5-development.py" "${PRISM_OFFLINE_TOOLS_DIR}")
    set_tests_properties(prism.kde_offline PROPERTIES LABELS "kde-offline;receipt;authority")
endif()
