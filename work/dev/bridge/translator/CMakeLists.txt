if(NOT TARGET PRISM::rmcc)
    message(FATAL_ERROR "Translator requires the static PRISM::rmcc and PRISM::m3e libraries")
endif()
find_package(Qt6 REQUIRED COMPONENTS Core Gui)
add_executable(prism-monet-translator
    generate_m3e.cpp
    ../adapter/kde_colors.cpp
    ../../seed/extraction.cpp)
target_compile_features(prism-monet-translator PRIVATE cxx_std_20)
set_target_properties(prism-monet-translator PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(prism-monet-translator PRIVATE ../adapter/include ../../seed)
target_link_libraries(prism-monet-translator PRIVATE PRISM::rmcc Qt6::Core Qt6::Gui)
target_compile_definitions(prism-monet-translator PRIVATE QT_NO_KEYWORDS)
target_compile_options(prism-monet-translator PRIVATE -ffp-contract=off)
if(DEFINED PRISM_MONET_RELEASE)
    target_compile_definitions(prism-monet-translator PRIVATE PRISM_MONET_RELEASE="${PRISM_MONET_RELEASE}")
endif()
install(TARGETS prism-monet-translator RUNTIME DESTINATION bin COMPONENT translator)
install(FILES ../LICENSE-STATUS.txt
    DESTINATION share/licenses/prism-monet-translator COMPONENT translator)
