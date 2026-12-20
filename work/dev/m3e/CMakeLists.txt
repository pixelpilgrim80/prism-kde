cmake_minimum_required(VERSION 3.20)
project(prism_m3e LANGUAGES CXX)

add_library(prism_m3e STATIC
  src/color_space.cpp
  src/quantizer_wu.cpp
  src/quantizer_wsmeans.cpp
  src/quantizer_celebi.cpp
  src/score.cpp
  src/palettes.cpp
  src/roles.cpp
)
add_library(PRISM::m3e ALIAS prism_m3e)

target_compile_features(prism_m3e PUBLIC cxx_std_20)
set_target_properties(prism_m3e PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(prism_m3e PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(prism_m3e PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

add_executable(prism-m3e-cli src/cli_main.cpp)
target_link_libraries(prism-m3e-cli PRIVATE prism_m3e)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(prism-m3e-cli PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

if(BUILD_TESTING)
  add_executable(test_m3e_seed tests/test_seed_p06.cpp)
  target_link_libraries(test_m3e_seed PRIVATE prism_m3e)
  add_test(NAME prism_m3e.seed_p06 COMMAND test_m3e_seed)

  add_executable(test_m3e_engine_roles tests/test_engine_and_roles.cpp)
  target_link_libraries(test_m3e_engine_roles PRIVATE prism_m3e)
  add_test(NAME prism_m3e.engine_and_roles COMMAND test_m3e_engine_roles)

  add_executable(test_m3e_google_golden tests/test_google_golden.cpp)
  target_link_libraries(test_m3e_google_golden PRIVATE prism_m3e)
  add_test(NAME prism_m3e.google_golden COMMAND test_m3e_google_golden)

  foreach(t IN ITEMS test_m3e_seed test_m3e_engine_roles test_m3e_google_golden)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
      target_compile_options(${t} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
    endif()
  endforeach()
endif()
