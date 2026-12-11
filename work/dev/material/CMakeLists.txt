# PRISM Material — product 5.1 RC. Legacy CMake/ABI identifiers below are intentional.
cmake_minimum_required(VERSION 3.20)
project(monet_kde_rmcc_probe VERSION 0.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_library(monet_kde_core STATIC src/hct.cpp src/refiner.cpp)
target_include_directories(monet_kde_core PUBLIC include)
target_compile_options(monet_kde_core PRIVATE -Wall -Wextra -Wpedantic)
add_executable(monet-kde-lab src/main.cpp)
target_link_libraries(monet-kde-lab PRIVATE monet_kde_core)
add_executable(monet-kde-tests tests/test_core.cpp)
target_link_libraries(monet-kde-tests PRIVATE monet_kde_core)
enable_testing()
add_test(NAME core COMMAND monet-kde-tests)

include(GNUInstallDirs)
install(TARGETS monet_kde_core monet-kde-lab
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}/prism-rmcc"
    RUNTIME DESTINATION bin)
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(FILES LICENSE NOTICE DESTINATION share/licenses/prism-rmcc)
