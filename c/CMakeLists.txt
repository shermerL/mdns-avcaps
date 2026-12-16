cmake_minimum_required(VERSION 3.16)
project(mdns_avcaps LANGUAGES C)

set(_install_default OFF)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(_install_default ON)
endif()
option(MDNS_AVCAPS_INSTALL "Generate installation rules" "${_install_default}")
option(MDNS_AVCAPS_BUILD_TESTS "Build the C API and vector tests" OFF)
option(MDNS_AVCAPS_BUILD_EXAMPLES "Build the C camera and display example" OFF)

add_library(mdns_avcaps STATIC src/mdns_avcaps.c)
add_library(mdns_avcaps::mdns_avcaps ALIAS mdns_avcaps)
target_compile_features(mdns_avcaps PRIVATE c_std_99)
target_include_directories(mdns_avcaps PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")

if(MDNS_AVCAPS_BUILD_EXAMPLES)
    add_executable(mdns_avcaps_camera_display examples/camera_display.c)
    target_compile_features(mdns_avcaps_camera_display PRIVATE c_std_99)
    target_link_libraries(mdns_avcaps_camera_display PRIVATE mdns_avcaps::mdns_avcaps)
endif()

if(MDNS_AVCAPS_BUILD_TESTS)
    enable_testing()
    foreach(test IN ITEMS public_api vectors)
        add_executable(mdns_avcaps_${test} tests/c/${test}.c)
        target_compile_features(mdns_avcaps_${test} PRIVATE c_std_99)
        target_link_libraries(mdns_avcaps_${test} PRIVATE mdns_avcaps::mdns_avcaps)
    endforeach()
    set(_vectors "${CMAKE_CURRENT_SOURCE_DIR}/../test-vectors")
    add_test(NAME mdns_avcaps_public_api COMMAND mdns_avcaps_public_api)
    add_test(NAME mdns_avcaps_vectors COMMAND mdns_avcaps_vectors
        "${_vectors}/codec.tsv" "${_vectors}/matching.tsv")
endif()

if(MDNS_AVCAPS_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)
    set(_config_dir "${CMAKE_INSTALL_LIBDIR}/cmake/mdns_avcaps")
    target_include_directories(mdns_avcaps PUBLIC
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")

    install(TARGETS mdns_avcaps EXPORT mdns_avcapsTargets
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
    install(FILES include/mdns_avcaps.h include/mdns_avcaps.hpp
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
    install(FILES ../LICENSE-MIT ../LICENSE-APACHE
        DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/mdns_avcaps")

    configure_package_config_file(cmake/mdns_avcapsConfig.cmake.in
        "${CMAKE_CURRENT_BINARY_DIR}/mdns_avcapsConfig.cmake"
        INSTALL_DESTINATION "${_config_dir}"
        NO_SET_AND_CHECK_MACRO)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/mdns_avcapsConfig.cmake"
        DESTINATION "${_config_dir}")
    install(EXPORT mdns_avcapsTargets NAMESPACE mdns_avcaps::
        DESTINATION "${_config_dir}")
endif()
