cmake_minimum_required(VERSION 3.20)
project(prism_rmcc LANGUAGES CXX)

add_library(prism_rmcc STATIC
  src/rmcc.cpp
)
add_library(PRISM::rmcc ALIAS prism_rmcc)

target_compile_features(prism_rmcc PUBLIC cxx_std_20)
set_target_properties(prism_rmcc PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(prism_rmcc PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_link_libraries(prism_rmcc PUBLIC PRISM::m3e)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(prism_rmcc PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

add_executable(prism-rmcc-cli src/cli_main.cpp)
target_link_libraries(prism-rmcc-cli PRIVATE PRISM::rmcc)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(prism-rmcc-cli PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

if(BUILD_TESTING)
  add_executable(test_rmcc_v2 tests/test_rmcc_v2.cpp)
  target_link_libraries(test_rmcc_v2 PRIVATE PRISM::rmcc)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(test_rmcc_v2 PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
  endif()
  add_test(NAME prism_rmcc.v2 COMMAND test_rmcc_v2)
endif()
