cmake_minimum_required(VERSION 3.26)
project(HairCollisionBodyFollow VERSION 0.2.17 LANGUAGES C CXX)

# CommonLibSSE-NG is installed once into a shared sibling directory.
# This project only imports the already-built static library; it does not
# FetchContent/add_subdirectory CommonLib, so CommonLib source objects are not
# recompiled for every HCBF working directory.
set(HCBF_COMMONLIB_PREFIX
    "${CMAKE_CURRENT_SOURCE_DIR}/../CommonLibSSE-NG-install"
    CACHE PATH "Shared CommonLibSSE-NG install prefix"
)

# HCBF targets the flat Skyrim SE/AE layout (not VR).
add_compile_definitions(
    EXCLUSIVE_SKYRIM_FLAT=1
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

find_package(CommonLibSSE CONFIG REQUIRED
    PATHS "${HCBF_COMMONLIB_PREFIX}/lib/cmake/CommonLibSSE"
    NO_DEFAULT_PATH
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/Plugin.cpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/Plugin.cpp
    @ONLY
)

# The build tag shown in the log comes from version.txt (the same single line package.bat uses
# for the ZIP name), so the log and the package can never disagree.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/version.txt" HCBF_BUILD_TAG)
string(STRIP "${HCBF_BUILD_TAG}" HCBF_BUILD_TAG)
if(NOT HCBF_BUILD_TAG MATCHES "^[A-Za-z0-9][A-Za-z0-9._-]*$")
    message(FATAL_ERROR "version.txt must contain exactly one line of letters, digits, '.', '_' or '-'.")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/version.txt")
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/build_tag.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/hcbf_build_tag.h
    @ONLY
)

add_library(${PROJECT_NAME} SHARED
    src/main.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/Plugin.cpp
)

target_link_libraries(${PROJECT_NAME} PUBLIC CommonLibSSE::CommonLibSSE)
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)
target_compile_definitions(${PROJECT_NAME} PRIVATE __CMAKE_COMMONLIBSSE_PLUGIN=1)
target_precompile_headers(${PROJECT_NAME} PRIVATE include/PluginPCH.h)
target_compile_options(${PROJECT_NAME} PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/utf-8>
)
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)

option(HCBF_ANALYSIS_ONLY "Build mapping diagnostics without FSMP position writeback" OFF)
if(HCBF_ANALYSIS_ONLY)
    target_compile_definitions(${PROJECT_NAME} PRIVATE HCBF_ANALYSIS_ONLY=1)
endif()
