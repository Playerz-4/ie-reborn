cmake_minimum_required(VERSION 3.21)

project(IERebornPhase73E LANGUAGES CXX)

# Phase 7.3E.1: CEF 156 dependency integration and compile-only verification.
# No browser launch, no CEF initialization, no registry writes.

option(IERBORN_PHASE73E_REQUIRE_CEF "Require CEF package (default ON)" ON)
set(CEF_ROOT "" CACHE PATH "Path to CEF binary distribution root for the target architecture")

if(NOT IERBORN_PHASE73E_REQUIRE_CEF)
  message(FATAL_ERROR "Phase 7.3E.1 requires CEF dependency integration (IERBORN_PHASE73E_REQUIRE_CEF=ON).")
endif()

if(NOT CEF_ROOT)
  message(FATAL_ERROR "Set -DCEF_ROOT=<path to CEF binary distribution root> (must match target architecture).")
endif()

get_filename_component(CEF_ROOT "${CEF_ROOT}" ABSOLUTE)
if(NOT EXISTS "${CEF_ROOT}/cmake/FindCEF.cmake")
  message(FATAL_ERROR "CEF_ROOT invalid: missing cmake/FindCEF.cmake at ${CEF_ROOT}")
endif()
if(NOT EXISTS "${CEF_ROOT}/include/cef_version.h")
  message(FATAL_ERROR "CEF_ROOT invalid: missing include/cef_version.h at ${CEF_ROOT}")
endif()
if(NOT EXISTS "${CEF_ROOT}/libcef_dll")
  message(FATAL_ERROR "CEF_ROOT invalid: missing libcef_dll at ${CEF_ROOT}")
endif()
if(NOT EXISTS "${CEF_ROOT}/Release/libcef.lib")
  message(FATAL_ERROR "CEF_ROOT invalid: missing Release/libcef.lib at ${CEF_ROOT}")
endif()

# ---- Version validation (approved D.2 baseline) ----
set(IERBORN_EXPECTED_CEF_VERSION_MAJOR 156)
set(IERBORN_EXPECTED_CEF_VERSION_MINOR 0)
set(IERBORN_EXPECTED_CEF_VERSION_PATCH 35)
set(IERBORN_EXPECTED_CHROME_VERSION_BUILD 8078)
set(IERBORN_EXPECTED_CHROME_VERSION_PATCH 149)

file(READ "${CEF_ROOT}/include/cef_version.h" _CEF_VERSION_H)
string(REGEX MATCH "#define CEF_VERSION_MAJOR[ \t]+([0-9]+)" _m "${_CEF_VERSION_H}")
set(_CEF_VERSION_MAJOR "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define CEF_VERSION_MINOR[ \t]+([0-9]+)" _m "${_CEF_VERSION_H}")
set(_CEF_VERSION_MINOR "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define CEF_VERSION_PATCH[ \t]+([0-9]+)" _m "${_CEF_VERSION_H}")
set(_CEF_VERSION_PATCH "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define CHROME_VERSION_BUILD[ \t]+([0-9]+)" _m "${_CEF_VERSION_H}")
set(_CHROME_VERSION_BUILD "${CMAKE_MATCH_1}")
string(REGEX MATCH "#define CHROME_VERSION_PATCH[ \t]+([0-9]+)" _m "${_CEF_VERSION_H}")
set(_CHROME_VERSION_PATCH "${CMAKE_MATCH_1}")

if(NOT "${_CEF_VERSION_MAJOR}" STREQUAL "${IERBORN_EXPECTED_CEF_VERSION_MAJOR}"
   OR NOT "${_CEF_VERSION_MINOR}" STREQUAL "${IERBORN_EXPECTED_CEF_VERSION_MINOR}"
   OR NOT "${_CEF_VERSION_PATCH}" STREQUAL "${IERBORN_EXPECTED_CEF_VERSION_PATCH}"
   OR NOT "${_CHROME_VERSION_BUILD}" STREQUAL "${IERBORN_EXPECTED_CHROME_VERSION_BUILD}"
   OR NOT "${_CHROME_VERSION_PATCH}" STREQUAL "${IERBORN_EXPECTED_CHROME_VERSION_PATCH}")
  message(FATAL_ERROR
    "CEF version mismatch. Expected CEF ${IERBORN_EXPECTED_CEF_VERSION_MAJOR}.${IERBORN_EXPECTED_CEF_VERSION_MINOR}.${IERBORN_EXPECTED_CEF_VERSION_PATCH} "
    "Chromium ${IERBORN_EXPECTED_CHROME_VERSION_BUILD}.${IERBORN_EXPECTED_CHROME_VERSION_PATCH} "
    "but found CEF ${_CEF_VERSION_MAJOR}.${_CEF_VERSION_MINOR}.${_CEF_VERSION_PATCH} "
    "Chromium ${_CHROME_VERSION_BUILD}.${_CHROME_VERSION_PATCH} at ${CEF_ROOT}")
endif()

message(STATUS "Phase73E: approved CEF version verified (${_CEF_VERSION_MAJOR}.${_CEF_VERSION_MINOR}.${_CEF_VERSION_PATCH}+chromium-${_CHROME_VERSION_BUILD}.${_CHROME_VERSION_PATCH})")

# ---- CEF CMake integration ----
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)

# Sandbox must remain enabled for future runtime targets. Never use --no-sandbox.
set(USE_SANDBOX ON CACHE BOOL "Chromium sandbox via bootstrap.exe" FORCE)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)

if(GEN_NINJA OR GEN_MAKEFILES)
  set(CEF_TARGET_OUT_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}")
else()
  set(CEF_TARGET_OUT_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>")
endif()

file(TO_CMAKE_PATH "${CEF_LIB_DEBUG}" CEF_LIB_DEBUG_FWD)
file(TO_CMAKE_PATH "${CEF_LIB_RELEASE}" CEF_LIB_RELEASE_FWD)
ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG_FWD}" "${CEF_LIB_RELEASE_FWD}")

# Compile-only dependency integration target. Does not initialize or launch CEF.
add_executable(Phase73ECefCheck
  src/cef/cef_dependency_check.cpp
)
target_include_directories(Phase73ECefCheck PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_compile_definitions(Phase73ECefCheck PRIVATE
  NOMINMAX
  WIN32_LEAN_AND_MEAN
  UNICODE
  _UNICODE
)
SET_EXECUTABLE_TARGET_PROPERTIES(Phase73ECefCheck)
add_dependencies(Phase73ECefCheck libcef_dll_wrapper)
target_link_libraries(Phase73ECefCheck PRIVATE
  libcef_lib
  libcef_dll_wrapper
  ${CEF_STANDARD_LIBS}
)

# Copy runtime resources/libs needed for a runnable binary layout check (no launch).
# This validates dependency presence; execution is not performed by CI.
COPY_FILES("Phase73ECefCheck" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
COPY_FILES("Phase73ECefCheck" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")

if(USE_SANDBOX)
  SET_LPAC_ACLS("Phase73ECefCheck")
endif()

message(STATUS "Phase73E: target arch=${CMAKE_GENERATOR_PLATFORM} cef_root=${CEF_ROOT}")
