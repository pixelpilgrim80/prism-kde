if(NOT TARGET Monet::Engine)
    find_package(MonetEngine CONFIG REQUIRED)
endif()
get_target_property(engine_kind Monet::Engine TYPE)
if(NOT engine_kind STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR "Translator requires the static Monet::Engine SDK")
endif()
add_executable(prism-monet-translator
    ../adapter/generate.cpp
    ../adapter/kde_colors.cpp
    ../adapter/engine_values.cpp)
target_include_directories(prism-monet-translator PRIVATE ../adapter/include)
target_link_libraries(prism-monet-translator PRIVATE Monet::Engine)
target_compile_options(prism-monet-translator PRIVATE -ffp-contract=off)
if(DEFINED PRISM_MONET_RELEASE)
    target_compile_definitions(prism-monet-translator PRIVATE PRISM_MONET_RELEASE="${PRISM_MONET_RELEASE}")
endif()
install(TARGETS prism-monet-translator RUNTIME DESTINATION bin COMPONENT translator)
install(FILES ../LICENSE-STATUS.txt
    DESTINATION share/licenses/prism-monet-translator COMPONENT translator)
