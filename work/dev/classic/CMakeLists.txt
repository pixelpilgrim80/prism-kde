# PRISM Classic — product 5.1 RC. Legacy CMake/ABI identifiers below are intentional.
cmake_minimum_required(VERSION 3.20)
project(monet_kde LANGUAGES CXX)

add_library(monet_wallpaper_colors STATIC src/argb.cpp src/wallpaper_colors.cpp)
target_include_directories(monet_wallpaper_colors PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(monet_wallpaper_colors PUBLIC cxx_std_20)
set_target_properties(monet_wallpaper_colors PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(monet_wallpaper_colors PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(wallpaper_colors_tests tests/wallpaper_colors_test.cpp)
    target_link_libraries(wallpaper_colors_tests PRIVATE monet_wallpaper_colors)
    foreach(case IN ITEMS argb zero positive duplicates main_order limits hints serialization malformed metadata)
        add_test(NAME wallpaper_colors.${case} COMMAND wallpaper_colors_tests ${case})
    endforeach()
endif()

add_library(monet_quantizer STATIC src/raster.cpp src/quantizer_map.cpp
    src/wu_quantizer.cpp src/lab_point_provider.cpp src/wsmeans_quantizer.cpp)
target_link_libraries(monet_quantizer PUBLIC monet_wallpaper_colors)
set_target_properties(monet_quantizer PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(monet_quantizer PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -ffp-contract=off)
endif()
if(BUILD_TESTING)
    add_executable(quantizer_tests tests/quantizer_test.cpp)
    target_link_libraries(quantizer_tests PRIVATE monet_quantizer)
    target_compile_definitions(quantizer_tests PRIVATE MONET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    foreach(case IN ITEMS raster dimensions map random wu lab wsmeans integration determinism fixtures)
        add_test(NAME quantizer.${case} COMMAND quantizer_tests ${case})
    endforeach()
endif()

# Explicit opt-in: no downloads, no dependency on external recovered files in normal builds.
set(MONET_ANDROID_ANALYSIS_DIR "" CACHE PATH "Recovered Googlebook analysis directory for host Java differential")
if(BUILD_TESTING AND MONET_ANDROID_ANALYSIS_DIR)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    find_program(MONET_JAVA java REQUIRED)
    find_program(MONET_JAVAC javac REQUIRED)
    add_test(NAME quantizer.android_host_differential
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/android_reference.py"
            --sources "${MONET_ANDROID_ANALYSIS_DIR}" --executable $<TARGET_FILE:quantizer_tests>)
endif()

add_library(monet_color_selection STATIC src/cam16.cpp src/color_selection.cpp)
target_link_libraries(monet_color_selection PUBLIC monet_quantizer)
set_target_properties(monet_color_selection PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(monet_color_selection PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -ffp-contract=off)
endif()
if(BUILD_TESTING)
    add_executable(color_selection_tests tests/color_selection_test.cpp)
    target_link_libraries(color_selection_tests PRIVATE monet_color_selection)
    target_compile_definitions(color_selection_tests PRIVATE MONET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    foreach(case IN ITEMS cam main zero thresholds stop integration fixtures repeat framework_fixture)
        add_test(NAME selection.${case} COMMAND color_selection_tests ${case})
    endforeach()
    if(MONET_ANDROID_ANALYSIS_DIR)
        add_test(NAME selection.android_host_differential
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/selection_reference.py"
                --sources "${MONET_ANDROID_ANALYSIS_DIR}" --executable $<TARGET_FILE:color_selection_tests>
                --inputs "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/selection-input.txt")
    endif()
endif()

add_library(monet_palettes STATIC src/hct.cpp src/hct_solver.cpp src/tonal_palette.cpp
    src/temperature.cpp src/palette_recipes.cpp)
target_link_libraries(monet_palettes PUBLIC monet_color_selection)
set_target_properties(monet_palettes PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(monet_palettes PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -ffp-contract=off)
endif()
if(BUILD_TESTING)
    add_executable(palette_tests tests/palette_test.cpp)
    target_link_libraries(palette_tests PRIVATE monet_palettes)
    target_compile_definitions(palette_tests PRIVATE MONET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    foreach(case IN ITEMS hct tonal spec recipes temperature fixtures repeat)
        add_test(NAME palettes.${case} COMMAND palette_tests ${case})
    endforeach()
    if(MONET_ANDROID_ANALYSIS_DIR)
        add_test(NAME palettes.android_host_differential
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/palette_reference.py"
                --sources "${MONET_ANDROID_ANALYSIS_DIR}" --executable $<TARGET_FILE:palette_tests>
                --inputs "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/palettes-input.txt")
    endif()
endif()

# Phase 3E: deliberately restricted first DynamicColor module.
add_library(monet_dynamic_color STATIC src/dynamic_color.cpp src/tone_delta_pair.cpp src/contrast.cpp src/dynamic_background.cpp src/dynamic_two_background.cpp src/dynamic_tone_delta.cpp)
target_link_libraries(monet_dynamic_color PUBLIC monet_palettes)
set_target_properties(monet_dynamic_color PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(monet_dynamic_color PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -ffp-contract=off)
endif()

# Phase 3E-R2: isolated pair resolution, no semantic catalog extension.
if(BUILD_TESTING)
    add_executable(tone_delta_pair_tests tests/tone_delta_pair_test.cpp)
    target_link_libraries(tone_delta_pair_tests PRIVATE monet_dynamic_color)
    target_compile_definitions(tone_delta_pair_tests PRIVATE MONET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    foreach(case IN ITEMS model limits unsupported fixtures)
        add_test(NAME tone_delta.${case} COMMAND tone_delta_pair_tests ${case})
    endforeach()
    if(MONET_ANDROID_ANALYSIS_DIR)
        add_test(NAME tone_delta.java_host_differential
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/tone_delta_reference.py"
                --sources "${MONET_ANDROID_ANALYSIS_DIR}" --executable $<TARGET_FILE:tone_delta_pair_tests>)
    endif()
endif()

# Phase 3E-R3: contrast primitives, checked before extending resolution.
if(BUILD_TESTING)
    add_executable(dynamic_contrast_tests tests/dynamic_contrast_test.cpp)
    target_link_libraries(dynamic_contrast_tests PRIVATE monet_dynamic_color)
    target_compile_definitions(dynamic_contrast_tests PRIVATE MONET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    foreach(case IN ITEMS primitives limits unsupported)
        add_test(NAME dynamic_contrast.${case} COMMAND dynamic_contrast_tests ${case})
    endforeach()
    if(MONET_ANDROID_ANALYSIS_DIR)
        add_test(NAME dynamic_contrast.java_host_primitives
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dynamic_contrast_reference.py"
                --sources "${MONET_ANDROID_ANALYSIS_DIR}" --executable $<TARGET_FILE:dynamic_contrast_tests>
                --stage primitives)
    endif()
endif()
if(BUILD_TESTING)
    add_executable(dynamic_color_tests tests/dynamic_color_test.cpp)
    target_link_libraries(dynamic_color_tests PRIVATE monet_dynamic_color)
    target_compile_definitions(dynamic_color_tests PRIVATE MONET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    foreach(case IN ITEMS curve role unsupported)
        add_test(NAME dynamic_color.${case} COMMAND dynamic_color_tests ${case})
    endforeach()
    if(MONET_ANDROID_ANALYSIS_DIR)
        add_test(NAME dynamic_color.android_host_differential
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dynamic_color_reference.py"
                --sources "${MONET_ANDROID_ANALYSIS_DIR}" --executable $<TARGET_FILE:dynamic_color_tests>)
    endif()
endif()

# Phase 3E-R3-B: no pair, one already resolved background; no semantic catalog.
if(BUILD_TESTING)
    add_executable(dynamic_background_tests tests/dynamic_background_test.cpp)
    target_link_libraries(dynamic_background_tests PRIVATE monet_dynamic_color)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(dynamic_background_tests PRIVATE -ffp-contract=off)
    endif()
    foreach(case IN ITEMS rules limits unsupported)
        add_test(NAME dynamic_background.${case} COMMAND dynamic_background_tests ${case})
    endforeach()
    if(MONET_ANDROID_ANALYSIS_DIR)
        add_test(NAME dynamic_background.java_host_differential
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dynamic_background_reference.py"
                --sources "${MONET_ANDROID_ANALYSIS_DIR}" --executable $<TARGET_FILE:dynamic_background_tests>)
    endif()
endif()

# Offline characterization is optional when Python is available, and never needs Java.
if(BUILD_TESTING)
    find_package(Python3 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME dynamic_background.fixtures
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dynamic_background_reference.py"
                --executable $<TARGET_FILE:dynamic_background_tests>)
    endif()
endif()

# R3-C: two resolved numeric backgrounds, no pair or recursive role graph.
if(BUILD_TESTING)
    add_executable(dynamic_two_background_tests tests/dynamic_two_background_test.cpp)
    target_link_libraries(dynamic_two_background_tests PRIVATE monet_dynamic_color)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(dynamic_two_background_tests PRIVATE -ffp-contract=off)
    endif()
    foreach(case IN ITEMS rules limits unsupported)
        add_test(NAME dynamic_two_background.${case} COMMAND dynamic_two_background_tests ${case})
    endforeach()
    if(Python3_Interpreter_FOUND)
        add_test(NAME dynamic_two_background.fixtures
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dynamic_two_background_reference.py"
                --executable $<TARGET_FILE:dynamic_two_background_tests>)
    endif()
    if(MONET_ANDROID_ANALYSIS_DIR)
        add_test(NAME dynamic_two_background.java_host_differential
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dynamic_two_background_reference.py"
                --sources "${MONET_ANDROID_ANALYSIS_DIR}" --executable $<TARGET_FILE:dynamic_two_background_tests>)
    endif()
endif()

# R3-D: pair requests with numeric backgrounds and explicit resolved peer anchors.
if(BUILD_TESTING)
    add_executable(dynamic_tone_delta_tests tests/dynamic_tone_delta_test.cpp)
    target_link_libraries(dynamic_tone_delta_tests PRIVATE monet_dynamic_color)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(dynamic_tone_delta_tests PRIVATE -ffp-contract=off)
    endif()
    foreach(case IN ITEMS rules limits unsupported)
        add_test(NAME dynamic_tone_delta.${case} COMMAND dynamic_tone_delta_tests ${case})
    endforeach()
    if(Python3_Interpreter_FOUND)
        add_test(NAME dynamic_tone_delta.fixtures
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dynamic_tone_delta_reference.py"
                --executable $<TARGET_FILE:dynamic_tone_delta_tests>)
    endif()
    if(MONET_ANDROID_ANALYSIS_DIR)
        add_test(NAME dynamic_tone_delta.java_host_differential
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dynamic_tone_delta_reference.py"
                --sources "${MONET_ANDROID_ANALYSIS_DIR}" --executable $<TARGET_FILE:dynamic_tone_delta_tests>)
    endif()
endif()

# R3-E2a: inert role/definition/context values. Deliberately no chromatic target links.
add_library(monet_role_identity STATIC src/dynamic_role_identity.cpp)
target_include_directories(monet_role_identity PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(monet_role_identity PUBLIC cxx_std_20)
set_target_properties(monet_role_identity PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(monet_role_identity PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)
endif()
if(BUILD_TESTING)
    add_executable(dynamic_role_identity_tests tests/dynamic_role_identity_test.cpp)
    target_link_libraries(dynamic_role_identity_tests PRIVATE monet_role_identity)
    foreach(case IN ITEMS same_name lookup missing duplicate contexts versions absent null_override requests stability invalid order)
        add_test(NAME dynamic_role_identity.${case} COMMAND dynamic_role_identity_tests ${case})
    endforeach()
    if(Python3_Interpreter_FOUND)
        add_test(NAME dynamic_role_identity.fixtures
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dynamic_role_identity_reference.py"
                --executable $<TARGET_FILE:dynamic_role_identity_tests>)
    endif()
    if(MONET_ANDROID_ANALYSIS_DIR)
        add_test(NAME dynamic_role_identity.java_structural
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dynamic_role_identity_reference.py"
                --sources "${MONET_ANDROID_ANALYSIS_DIR}" --executable $<TARGET_FILE:dynamic_role_identity_tests>)
    endif()
endif()

# R3-E2b: inert dependency records and structural queries only.
add_library(monet_role_dependency STATIC src/dynamic_role_dependency.cpp)
target_link_libraries(monet_role_dependency PUBLIC monet_role_identity)
target_compile_features(monet_role_dependency PUBLIC cxx_std_20)
set_target_properties(monet_role_dependency PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(monet_role_dependency PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)
endif()
if(BUILD_TESTING)
    add_executable(dynamic_role_dependency_tests tests/dynamic_role_dependency_test.cpp)
    target_link_libraries(dynamic_role_dependency_tests PRIVATE monet_role_dependency)
    foreach(case IN ITEMS empty leaf chain multiple repeated names missing cycle self contexts states filters invalid order)
        add_test(NAME dynamic_role_dependency.${case} COMMAND dynamic_role_dependency_tests ${case})
    endforeach()
    if(Python3_Interpreter_FOUND)
        add_test(NAME dynamic_role_dependency.e1_structural
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dynamic_role_dependency_reference.py"
                --executable $<TARGET_FILE:dynamic_role_dependency_tests>)
    endif()
endif()

# R3-E2c: explicit request protocol, no automatic graph traversal or chromatic links.
add_library(monet_role_traversal STATIC src/dynamic_role_traversal.cpp)
target_link_libraries(monet_role_traversal PUBLIC monet_role_dependency)
target_compile_features(monet_role_traversal PUBLIC cxx_std_20)
set_target_properties(monet_role_traversal PROPERTIES CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(monet_role_traversal PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion)
endif()
if(BUILD_TESTING)
    add_executable(dynamic_role_traversal_tests tests/dynamic_role_traversal_test.cpp)
    target_link_libraries(dynamic_role_traversal_tests PRIVATE monet_role_traversal)
    foreach(case IN ITEMS empty root child chain siblings repeated names contexts unrequested undeclared unknown closed_parent double_complete failure self cycle untraversed_cycle order invalid snapshot)
        add_test(NAME dynamic_role_traversal.${case} COMMAND dynamic_role_traversal_tests ${case})
    endforeach()
    if(Python3_Interpreter_FOUND)
        add_test(NAME dynamic_role_traversal.e1_replay
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/dynamic_role_traversal_reference.py"
                --executable $<TARGET_FILE:dynamic_role_traversal_tests>)
    endif()
endif()

# PRISM Engine: self-contained Google roles, palettes and dynamic color only.
# INPUT retains its existing wallpaper, quantizer and seed-selection libraries.
# CAM16 is shared algorithmically with seed selection but must also be compiled
# into this standalone archive for HCT/palette generation; no link to INPUT.
set(monet_engine_sources
    src/engine.cpp src/role_resolver.cpp src/semantic_catalog.cpp src/catalog_helpers.cpp
    src/argb.cpp src/cam16.cpp)
foreach(component IN ITEMS monet_palettes monet_dynamic_color)
    get_target_property(component_sources ${component} SOURCES)
    list(APPEND monet_engine_sources ${component_sources})
endforeach()
add_library(monet_engine STATIC ${monet_engine_sources})
add_library(Monet::Engine ALIAS monet_engine)
target_compile_features(monet_engine PUBLIC cxx_std_20)
target_include_directories(monet_engine PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
set_target_properties(monet_engine PROPERTIES CXX_EXTENSIONS OFF EXPORT_NAME Engine)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(monet_engine PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -ffp-contract=off)
endif()
export(TARGETS monet_engine NAMESPACE Monet:: FILE "${CMAKE_CURRENT_BINARY_DIR}/MonetEngineConfig.cmake")
if(BUILD_TESTING)
    add_executable(engine_tests tests/engine_test.cpp)
    target_link_libraries(engine_tests PRIVATE Monet::Engine)
    target_include_directories(engine_tests PRIVATE src)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(engine_tests PRIVATE -ffp-contract=off)
    endif()
    foreach(case IN ITEMS pipeline conditional pair versions repeated)
        add_test(NAME engine.${case} COMMAND engine_tests ${case})
    endforeach()
    if(MONET_ANDROID_ANALYSIS_DIR)
        add_test(NAME engine.java_host_integration COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/engine_reference.py"
            --sources "${MONET_ANDROID_ANALYSIS_DIR}" --executable $<TARGET_FILE:engine_tests>)
    endif()
endif()

if(BUILD_TESTING)
    add_executable(complete_engine_tests tests/complete_engine_test.cpp)
    target_link_libraries(complete_engine_tests PRIVATE Monet::Engine)
    target_include_directories(complete_engine_tests PRIVATE src)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(complete_engine_tests PRIVATE -ffp-contract=off)
    endif()
    foreach(case IN ITEMS api surfaces accents extras single_seed)
        add_test(NAME complete_engine.${case} COMMAND complete_engine_tests ${case})
    endforeach()
    if(MONET_ANDROID_ANALYSIS_DIR)
        add_test(NAME complete_engine.java_host_end_to_end COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/complete_reference.py"
            --sources "${MONET_ANDROID_ANALYSIS_DIR}" --executable $<TARGET_FILE:complete_engine_tests>)
    endif()
endif()

# KDE adapter R1 is a separate Qt-free consumer of the public Engine API.
option(MONET_BUILD_KDE_ADAPTER "Build the native .colors generator" OFF)
if(MONET_BUILD_KDE_ADAPTER)
    add_subdirectory(adapters/kde)
endif()

# Relocatable /usr installation via DESTDIR; never installed by configuring/building.
include(cmake/MonetInstall.cmake)

option(MONET_BUILD_WALLPAPER_ADAPTER "Build explicit image pipeline and opt-in Plasma observer" OFF)
if(MONET_BUILD_WALLPAPER_ADAPTER AND MONET_BUILD_KDE_ADAPTER)
    add_subdirectory(adapters/wallpaper)
endif()
