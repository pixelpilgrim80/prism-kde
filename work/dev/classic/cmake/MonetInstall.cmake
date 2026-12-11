# Packaging metadata and install rules only. No chromatic changes.
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
set(MONET_PACKAGE_VERSION 0.1.0)
target_include_directories(monet_engine PUBLIC "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
install(TARGETS monet_engine EXPORT MonetEngineTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT core)
install(FILES "${PROJECT_SOURCE_DIR}/include/monet/engine.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/monet" COMPONENT core)
install(EXPORT MonetEngineTargets NAMESPACE Monet:: FILE MonetEngineTargets.cmake
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/MonetEngine" COMPONENT core)
configure_package_config_file("${PROJECT_SOURCE_DIR}/cmake/MonetEngineConfig.cmake.in"
    "${PROJECT_BINARY_DIR}/MonetEngineConfig.install.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/MonetEngine")
write_basic_package_version_file("${PROJECT_BINARY_DIR}/MonetEngineConfigVersion.cmake"
    VERSION "${MONET_PACKAGE_VERSION}" COMPATIBILITY ExactVersion)
install(FILES "${PROJECT_BINARY_DIR}/MonetEngineConfig.install.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/MonetEngine" RENAME MonetEngineConfig.cmake COMPONENT core)
install(FILES "${PROJECT_BINARY_DIR}/MonetEngineConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/MonetEngine" COMPONENT core)
install(FILES "${PROJECT_SOURCE_DIR}/packaging/arch/docs/core.md"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/doc/monet-kde-core" RENAME README.md COMPONENT core)
install(FILES "${PROJECT_SOURCE_DIR}/packaging/arch/docs/LICENSE-STATUS.txt"
    DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/licenses/monet-kde-core" COMPONENT core)
if(TARGET monet_kde_colors)
    target_include_directories(monet_kde_colors PUBLIC "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
    install(TARGETS monet_kde_colors EXPORT MonetKDETargets
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT colors)
    install(TARGETS monet_kde_generate RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT colors)
    install(FILES "${PROJECT_SOURCE_DIR}/adapters/kde/include/monet/kde_colors.h"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/monet" COMPONENT colors)
    install(EXPORT MonetKDETargets NAMESPACE Monet:: FILE MonetKDETargets.cmake
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/MonetKDE" COMPONENT colors)
    configure_package_config_file("${PROJECT_SOURCE_DIR}/cmake/MonetKDEConfig.cmake.in"
        "${PROJECT_BINARY_DIR}/MonetKDEConfig.install.cmake"
        INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/MonetKDE")
    write_basic_package_version_file("${PROJECT_BINARY_DIR}/MonetKDEConfigVersion.cmake"
        VERSION "${MONET_PACKAGE_VERSION}" COMPATIBILITY ExactVersion)
    install(FILES "${PROJECT_BINARY_DIR}/MonetKDEConfig.install.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/MonetKDE" RENAME MonetKDEConfig.cmake COMPONENT colors)
    install(FILES "${PROJECT_BINARY_DIR}/MonetKDEConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/MonetKDE" COMPONENT colors)
    install(FILES "${PROJECT_SOURCE_DIR}/dist/kde-color-adapter-r1/MonetKDELight.colors"
        "${PROJECT_SOURCE_DIR}/dist/kde-color-adapter-r1/MonetKDEDark.colors"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/color-schemes" COMPONENT colors)
    install(FILES "${PROJECT_SOURCE_DIR}/packaging/arch/docs/colors.md"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/doc/monet-kde-colors" RENAME README.md COMPONENT colors)
    install(FILES "${PROJECT_SOURCE_DIR}/adapters/kde/mapping.md"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/doc/monet-kde-colors" RENAME MAPPING.md COMPONENT colors)
    install(FILES "${PROJECT_SOURCE_DIR}/packaging/arch/docs/LICENSE-STATUS.txt"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/licenses/monet-kde-colors" COMPONENT colors)
endif()
