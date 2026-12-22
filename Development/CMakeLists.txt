cmake_minimum_required(VERSION 3.21)

# CMake 3.21+ policy compatibility (GitHub runners may use newer CMake).
if(POLICY CMP0219)
  cmake_policy(SET CMP0219 NEW)
endif()

project(IEReborn LANGUAGES CXX)

if(NOT CEF_ROOT)
  message(FATAL_ERROR "Set -DCEF_ROOT=<path to CEF binary distribution root>")
endif()

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)

if(WIN32 AND NOT USE_ATL)
  message(FATAL_ERROR "IE Reborn requires ATL for the Browser Helper Object.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_definitions(
  UNICODE
  _UNICODE
  _CRT_SECURE_NO_WARNINGS
  _ATL_APARTMENT_THREADED
  CEF_USE_BOOTSTRAP
  CEF_API_VERSION=CEF_API_VERSION_LAST
)

add_compile_options(/utf-8 /W3)

if(GEN_NINJA OR GEN_MAKEFILES)
  set(IERB_OUT_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}")
else()
  set(IERB_OUT_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>")
endif()
set(CEF_TARGET_OUT_DIR "${IERB_OUT_DIR}")

add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)

# Normalize Windows backslashes before passing paths to CEF macros.
file(TO_CMAKE_PATH "${CEF_LIB_DEBUG}" CEF_LIB_DEBUG_FWD)
file(TO_CMAKE_PATH "${CEF_LIB_RELEASE}" CEF_LIB_RELEASE_FWD)
file(TO_CMAKE_PATH "${CEF_BINARY_DIR}" CEF_BINARY_DIR_FWD)
file(TO_CMAKE_PATH "${CEF_RESOURCE_DIR}" CEF_RESOURCE_DIR_FWD)
ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG_FWD}" "${CEF_LIB_RELEASE_FWD}")

# BHO: lives inside iexplore.exe and owns the overlay container window.
add_library(IERebornBHO SHARED
  src/ierb_atl.h
  src/ierb_common.h
  src/ierb_guids.h
  src/ierb_guids.cpp
  src/ierb_module.cpp
  src/ierb_bho.h
  src/ierb_bho.cpp
  src/ierb_command.h
  src/ierb_command.cpp
  src/ierb_bho.def
)
set_target_properties(IERebornBHO PROPERTIES
  OUTPUT_NAME "IERebornBHO"
  PREFIX ""
  RUNTIME_OUTPUT_DIRECTORY "${IERB_OUT_DIR}"
  LIBRARY_OUTPUT_DIRECTORY "${IERB_OUT_DIR}"
  ARCHIVE_OUTPUT_DIRECTORY "${IERB_OUT_DIR}"
)
SET_LIBRARY_TARGET_PROPERTIES(IERebornBHO)
target_link_libraries(IERebornBHO
  delayimp.lib
  ole32.lib oleaut32.lib oleacc.lib user32.lib shell32.lib shlwapi.lib uuid.lib
)

# Browser host: CEF client DLL loaded by the CEF bootstrap executable.
add_library(IERebornBrowser SHARED
  src/ierb_common.h
  src/ierb_config.h
  src/ierb_config.cpp
  src/ierb_host.h
  src/ierb_host.cpp
  src/ierb_host_win.cpp
  src/ierb_dialogs.h
  src/ierb_dialogs.cpp
  src/ierb_frame.h
  src/ierb_frame.cpp
)
set_target_properties(IERebornBrowser PROPERTIES
  OUTPUT_NAME "IERebornBrowser"
  PREFIX ""
  RUNTIME_OUTPUT_DIRECTORY "${IERB_OUT_DIR}"
  LIBRARY_OUTPUT_DIRECTORY "${IERB_OUT_DIR}"
  ARCHIVE_OUTPUT_DIRECTORY "${IERB_OUT_DIR}"
  VS_DEBUGGER_COMMAND "${IERB_OUT_DIR}/IERebornBrowser.exe"
)
SET_LIBRARY_TARGET_PROPERTIES(IERebornBrowser)
add_dependencies(IERebornBrowser libcef_dll_wrapper)
target_link_libraries(IERebornBrowser
  libcef_lib
  libcef_dll_wrapper
  ${CEF_STANDARD_LIBS}
  advapi32.lib comctl32.lib comdlg32.lib shell32.lib ole32.lib user32.lib
)

COPY_SINGLE_FILE(IERebornBrowser
  "${CEF_BINARY_DIR_FWD}/bootstrap.exe"
  "${IERB_OUT_DIR}/IERebornBrowser.exe"
)
COPY_FILES("IERebornBrowser" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR_FWD}" "${IERB_OUT_DIR}")
COPY_FILES("IERebornBrowser" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR_FWD}" "${IERB_OUT_DIR}")

if(USE_SANDBOX)
  SET_LPAC_ACLS("IERebornBrowser")
endif()
