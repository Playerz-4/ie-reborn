cmake_minimum_required(VERSION 3.21)

if(POLICY CMP0219)
  cmake_policy(SET CMP0219 NEW)
endif()

project(IERebornCompanion LANGUAGES CXX)

if(NOT CEF_ROOT)
  message(FATAL_ERROR "Set -DCEF_ROOT=<path to CEF binary distribution root>")
endif()

# The Chromium sandbox must never be disabled in this project.
if(DEFINED USE_SANDBOX AND NOT USE_SANDBOX)
  message(FATAL_ERROR "USE_SANDBOX=OFF is not permitted for IERebornCompanion.")
endif()
set(USE_SANDBOX ON CACHE BOOL "Chromium sandbox via bootstrap.exe" FORCE)

# The companion is BHO-free and must not require ATL.
set(USE_ATL OFF CACHE BOOL "Disable ATL (BHO-free companion)" FORCE)

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_definitions(
  UNICODE
  _UNICODE
  _CRT_SECURE_NO_WARNINGS
  CEF_USE_BOOTSTRAP
  CEF_API_VERSION=CEF_API_VERSION_LAST
)
add_compile_options(/utf-8 /W3)

if(GEN_NINJA OR GEN_MAKEFILES)
  set(COMPANION_OUT_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}")
else()
  set(COMPANION_OUT_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>")
endif()
set(CEF_TARGET_OUT_DIR "${COMPANION_OUT_DIR}")

add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)

file(TO_CMAKE_PATH "${CEF_LIB_DEBUG}" CEF_LIB_DEBUG_FWD)
file(TO_CMAKE_PATH "${CEF_LIB_RELEASE}" CEF_LIB_RELEASE_FWD)
file(TO_CMAKE_PATH "${CEF_BINARY_DIR}" CEF_BINARY_DIR_FWD)
file(TO_CMAKE_PATH "${CEF_RESOURCE_DIR}" CEF_RESOURCE_DIR_FWD)
ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG_FWD}" "${CEF_LIB_RELEASE_FWD}")

# Client DLL loaded by bootstrap.exe; exports RunWinMain.
add_library(IERebornCompanion SHARED
  src/companion_log.h
  src/companion_log.cpp
  src/companion_window.h
  src/companion_window.cpp
  src/companion_handler.h
  src/companion_handler.cpp
  src/companion_selftest.h
  src/companion_selftest.cpp
  src/companion_ie_sync.h
  src/companion_ie_sync.cpp
  src/companion_ie_com.h
  src/companion_ie_com.cpp
  src/companion_tab_manager.h
  src/companion_tab_manager.cpp
  src/companion_main_win.cpp
)
set_target_properties(IERebornCompanion PROPERTIES
  OUTPUT_NAME "IERebornCompanion"
  PREFIX ""
  RUNTIME_OUTPUT_DIRECTORY "${COMPANION_OUT_DIR}"
  LIBRARY_OUTPUT_DIRECTORY "${COMPANION_OUT_DIR}"
  ARCHIVE_OUTPUT_DIRECTORY "${COMPANION_OUT_DIR}"
  VS_DEBUGGER_COMMAND "${COMPANION_OUT_DIR}/IERebornCompanion.exe"
)
SET_LIBRARY_TARGET_PROPERTIES(IERebornCompanion)
add_dependencies(IERebornCompanion libcef_dll_wrapper)
target_link_libraries(IERebornCompanion
  libcef_lib
  libcef_dll_wrapper
  ${CEF_STANDARD_LIBS}
  comctl32.lib user32.lib gdi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib
)

# bootstrap.exe is renamed to IERebornCompanion.exe. It loads
# IERebornCompanion.dll and passes a valid sandbox_info to RunWinMain.
COPY_SINGLE_FILE(IERebornCompanion
  "${CEF_BINARY_DIR_FWD}/bootstrap.exe"
  "${COMPANION_OUT_DIR}/IERebornCompanion.exe"
)
COPY_FILES("IERebornCompanion" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR_FWD}" "${COMPANION_OUT_DIR}")
COPY_FILES("IERebornCompanion" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR_FWD}" "${COMPANION_OUT_DIR}")

if(USE_SANDBOX)
  SET_LPAC_ACLS("IERebornCompanion")
endif()
