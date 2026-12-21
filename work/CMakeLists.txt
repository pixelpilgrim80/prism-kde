cmake_minimum_required(VERSION 3.28)
project(PrismMonet VERSION 5.3.10 LANGUAGES CXX)

include(CTest)

option(PRISM_BUILD_DESKTOP "Build KDE Plasma 6 desktop components (Seed, Translator, Live)" ON)

# Pure C++20 chromatic core (zero Qt/KDE dependencies):
#   - libprism_m3e: Seed P06 + Material 3 Expressive / CMF 2026 + single-seed triadic functional palettes
#   - libprism_rmcc: RMCC v2 conservative WCAG 2.2 guarantor on continuous TonalPalette T0..T100
add_subdirectory(dev/m3e m3e)
add_subdirectory(dev/rmcc rmcc)

if(PRISM_BUILD_DESKTOP)
    # Load KDEInstallDirs (Qt6) before Qt6's GNUInstallDirs to avoid ECM variable warnings.
    set(QT_MAJOR_VERSION 6)
    find_package(ECM REQUIRED NO_MODULE)
    list(APPEND CMAKE_MODULE_PATH "${ECM_MODULE_PATH}")
    include(KDEInstallDirs)
    add_subdirectory(dev/seed seed)
    add_subdirectory(dev/bridge/translator translator)
    add_subdirectory(dev/live live)
endif()
