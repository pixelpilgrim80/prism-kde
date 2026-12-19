cmake_minimum_required(VERSION 3.28)
project(prism_monet_alpha LANGUAGES CXX)
find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui DBus)
find_package(KF6Config REQUIRED)
find_package(KF6Screen REQUIRED)
find_package(KF6Package REQUIRED)
find_package(KF6CoreAddons REQUIRED)
find_package(Plasma REQUIRED)
include(GNUInstallDirs)

add_executable(prism-monet-alpha-bin src/prism-monet-live.cpp src/desktop-autorita.cpp)
set_target_properties(prism-monet-alpha-bin PROPERTIES AUTOMOC ON CXX_EXTENSIONS OFF)
target_compile_features(prism-monet-alpha-bin PRIVATE cxx_std_20)
target_include_directories(prism-monet-alpha-bin PRIVATE ../wallpaper/native)
target_link_libraries(prism-monet-alpha-bin PRIVATE Qt6::Core Qt6::Gui Qt6::DBus KF6::ConfigCore)
if(DEFINED PRISM_MONET_RELEASE)
    target_compile_definitions(prism-monet-alpha-bin PRIVATE PRISM_MONET_RELEASE="${PRISM_MONET_RELEASE}")
else()
    target_compile_definitions(prism-monet-alpha-bin PRIVATE PRISM_MONET_RELEASE="5.2.4-rc1-q06")
endif()

add_executable(prism-live-observer ../bridge/native_observer.cpp)
set_target_properties(prism-live-observer PROPERTIES OUTPUT_NAME observer AUTOMOC ON)
target_compile_definitions(prism-live-observer PRIVATE PRISM_LIVE_THEME)
target_link_libraries(prism-live-observer PRIVATE Qt6::Gui Qt6::DBus KF6::Screen Plasma::Plasma)

add_executable(prism-live-resolver
    ../wallpaper/native/path_resolver.cpp
    ../wallpaper/native/plasma_default_wallpaper.cpp)
set_target_properties(prism-live-resolver PROPERTIES OUTPUT_NAME resolver)
target_compile_definitions(prism-live-resolver PRIVATE PRISM_LIVE_DEFAULT)
target_link_libraries(prism-live-resolver PRIVATE Qt6::Gui KF6::Package KF6::CoreAddons KF6::ConfigCore Plasma::Plasma)

install(TARGETS prism-live-observer prism-live-resolver
    RUNTIME DESTINATION ${CMAKE_INSTALL_LIBDIR}/prism-monet-alpha/live COMPONENT alpha_runtime)
install(FILES
    runtime/catalogo.py
    runtime/produttore.py
    runtime/tentativo.py
    runtime/prewarm.py
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/prism-monet-alpha COMPONENT alpha_runtime)
install(PROGRAMS
    runtime/launcher.sh
    runtime/worker.sh
    runtime/prewarm.sh
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/prism-monet-alpha COMPONENT alpha_runtime)
install(FILES CONTRATTO-Q06.md
    DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/prism-monet-alpha-runtime COMPONENT alpha_runtime)
install(FILES LICENSE-STATUS.txt
    DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/prism-monet-alpha-runtime COMPONENT alpha_runtime)

install(TARGETS prism-monet-alpha-bin
    RUNTIME DESTINATION ${CMAKE_INSTALL_LIBDIR}/prism-monet-alpha COMPONENT alpha_live)
install(PROGRAMS prism-monet-alpha
    DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT alpha_live)
install(FILES prism-monet-alpha.service
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/systemd/user COMPONENT alpha_live)
install(FILES LICENSE-STATUS.txt
    DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/prism-monet-alpha-live COMPONENT alpha_live)
