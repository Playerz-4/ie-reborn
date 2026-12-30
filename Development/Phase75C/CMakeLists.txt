cmake_minimum_required(VERSION 3.21)
project(IERebornPhase75C LANGUAGES CXX)

# Phase 7.5.3C: standalone CEF host runtime integration.
# Reuses Phase73E CEF lifecycle/browser/navigation code and Phase75 authenticated IPC/router.

option(IERBORN_PHASE75C_REQUIRE_CEF "Require CEF package (default ON)" ON)
set(CEF_ROOT "" CACHE PATH "Path to CEF binary distribution root for the target architecture")

if(NOT IERBORN_PHASE75C_REQUIRE_CEF)
  message(FATAL_ERROR "Phase 7.5.3C requires CEF dependency integration (IERBORN_PHASE75C_REQUIRE_CEF=ON).")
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

# Approved D.2 baseline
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
  message(FATAL_ERROR "CEF version mismatch. Expected 156.0.35 chromium 8078.149 but found ${_CEF_VERSION_MAJOR}.${_CEF_VERSION_MINOR}.${_CEF_VERSION_PATCH} chromium ${_CHROME_VERSION_BUILD}.${_CHROME_VERSION_PATCH}")
endif()
message(STATUS "Phase75C: approved CEF version verified (${_CEF_VERSION_MAJOR}.${_CEF_VERSION_MINOR}.${_CEF_VERSION_PATCH}+chromium-${_CHROME_VERSION_BUILD}.${_CHROME_VERSION_PATCH})")

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)
set(USE_SANDBOX ON CACHE BOOL "Chromium sandbox enabled (bootstrap.exe)" FORCE)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_definitions(CEF_USE_BOOTSTRAP)
add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)

if(GEN_NINJA OR GEN_MAKEFILES)
  set(CEF_TARGET_OUT_DIR "${CMAKE_BINARY_DIR}/${CMAKE_BUILD_TYPE}")
else()
  set(CEF_TARGET_OUT_DIR "${CMAKE_BINARY_DIR}/$<CONFIG>")
endif()
file(TO_CMAKE_PATH "${CEF_LIB_DEBUG}" CEF_LIB_DEBUG_FWD)
file(TO_CMAKE_PATH "${CEF_LIB_RELEASE}" CEF_LIB_RELEASE_FWD)
ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG_FWD}" "${CEF_LIB_RELEASE_FWD}")

set(PHASE75C_COMMON_DEFS NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
set(PHASE73E_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../Phase73E/src")
set(PHASE75_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../Phase75/src")

# ---- Shared runtime core (CEF + Phase73E browser + Phase75 router/IPC) ----
add_library(Phase75CRuntimeCore STATIC
  ${PHASE73E_SRC}/cef/CefLifecycleManager.cpp
  ${PHASE73E_SRC}/cef/CefRuntime.cpp
  ${PHASE73E_SRC}/browser/CefBrowserClient.cpp
  ${PHASE73E_SRC}/browser/CefBrowserDiagnostics.cpp
  ${PHASE73E_SRC}/browser/CefBrowserInstance.cpp
  ${PHASE73E_SRC}/browser/CefBrowserManager.cpp
  ${PHASE73E_SRC}/navigation/BrowserNavigationController.cpp
  ${PHASE73E_SRC}/host/BrowserHostLayout.cpp
  ${PHASE73E_SRC}/host/BrowserHostWindow.cpp
  ${PHASE75_SRC}/router/NavigationRouter.cpp
  ${PHASE75_SRC}/ipc/IpcProtocol.cpp
  ${PHASE75_SRC}/ipc/IpcCrypto.cpp
  ${PHASE75_SRC}/ipc/IpcIdentity.cpp
  ${PHASE75_SRC}/ipc/NamedPipe.cpp
  ${PHASE75_SRC}/ipc/IpcAuth.cpp
  ${PHASE75_SRC}/ipc/IpcServer.cpp
  ${PHASE75_SRC}/ipc/IpcBootstrap.cpp
  ${PHASE75_SRC}/ipc/IpcClient.cpp
  src/runtime/RebornNavigationBridge.cpp
  src/runtime/RebornCefHostRuntime.cpp
  src/runtime/Level2Evidence.cpp
)
target_include_directories(Phase75CRuntimeCore PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${PHASE73E_SRC}
  ${PHASE75_SRC}
)
target_compile_definitions(Phase75CRuntimeCore PUBLIC ${PHASE75C_COMMON_DEFS})
SET_LIBRARY_TARGET_PROPERTIES(Phase75CRuntimeCore)
add_dependencies(Phase75CRuntimeCore libcef_dll_wrapper)
target_link_libraries(Phase75CRuntimeCore PUBLIC libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS} advapi32 bcrypt crypt32 ole32 oleaut32 shlwapi uuid user32 gdi32)

# ---- Standalone CEF host (DLL loaded by CEF bootstrap.exe; sandbox ON) ----
add_library(Phase75CHost SHARED
  src/host/Phase75CHostMain.cpp
  src/host/StandaloneBrowserWindow.cpp
)
target_include_directories(Phase75CHost PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${PHASE73E_SRC} ${PHASE75_SRC})
target_compile_definitions(Phase75CHost PRIVATE ${PHASE75C_COMMON_DEFS})
SET_LIBRARY_TARGET_PROPERTIES(Phase75CHost)
add_dependencies(Phase75CHost libcef_dll_wrapper)
target_link_libraries(Phase75CHost PRIVATE Phase75CRuntimeCore libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})
COPY_FILES("Phase75CHost" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
COPY_FILES("Phase75CHost" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")
if(EXISTS "${CEF_ROOT}/Release/bootstrap.exe")
  add_custom_command(TARGET Phase75CHost POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CEF_ROOT}/Release/bootstrap.exe" "${CEF_TARGET_OUT_DIR}/Phase75CHost.exe"
    COMMENT "Phase75C: replacing Phase75CHost.exe with CEF bootstrap.exe (sandbox ON)")
else()
  message(FATAL_ERROR "Phase75C: missing CEF bootstrap.exe at ${CEF_ROOT}/Release/bootstrap.exe (required for sandbox ON)")
endif()
if(USE_SANDBOX)
  SET_LPAC_ACLS("Phase75CHost")
endif()

# ---- Unit tests (router/bridge logic, built in CEF-configured project) ----
add_executable(Phase75CNavigationBridgeTests
  tests/navigation_bridge_tests.cpp
  ${PHASE75_SRC}/router/NavigationRouter.cpp
)
target_include_directories(Phase75CNavigationBridgeTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${PHASE73E_SRC} ${PHASE75_SRC})
target_compile_definitions(Phase75CNavigationBridgeTests PRIVATE ${PHASE75C_COMMON_DEFS})
target_link_libraries(Phase75CNavigationBridgeTests PRIVATE advapi32 ole32 oleaut32 shlwapi uuid)

# ---- Level 3 window-binding validation tests (real Win32 HWNDs) ----
add_executable(Phase75CWindowBindingTests
  tests/window_binding_tests.cpp
)
target_include_directories(Phase75CWindowBindingTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${PHASE73E_SRC} ${PHASE75_SRC})
target_compile_definitions(Phase75CWindowBindingTests PRIVATE ${PHASE75C_COMMON_DEFS})
target_link_libraries(Phase75CWindowBindingTests PRIVATE user32)

# ---- IPC-to-CEF-host runtime smoke (real CEF, real IPC, sandbox ON; DLL + bootstrap.exe) ----
add_library(Phase75CIpcHostSmokeTests SHARED
  tests/ipc_host_smoke_tests.cpp
)
target_include_directories(Phase75CIpcHostSmokeTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${PHASE73E_SRC} ${PHASE75_SRC})
target_compile_definitions(Phase75CIpcHostSmokeTests PRIVATE ${PHASE75C_COMMON_DEFS})
SET_LIBRARY_TARGET_PROPERTIES(Phase75CIpcHostSmokeTests)
add_dependencies(Phase75CIpcHostSmokeTests libcef_dll_wrapper Phase75CHost)
target_link_libraries(Phase75CIpcHostSmokeTests PRIVATE Phase75CRuntimeCore libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS} dbghelp)
COPY_FILES("Phase75CIpcHostSmokeTests" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
COPY_FILES("Phase75CIpcHostSmokeTests" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")
if(EXISTS "${CEF_ROOT}/Release/bootstrap.exe")
  add_custom_command(TARGET Phase75CIpcHostSmokeTests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CEF_ROOT}/Release/bootstrap.exe" "${CEF_TARGET_OUT_DIR}/Phase75CIpcHostSmokeTests.exe"
    COMMENT "Phase75C: replacing Phase75CIpcHostSmokeTests.exe with CEF bootstrap.exe (sandbox ON)")
else()
  message(FATAL_ERROR "Phase75C: missing CEF bootstrap.exe at ${CEF_ROOT}/Release/bootstrap.exe (required for sandbox ON)")
endif()
if(USE_SANDBOX)
  SET_LPAC_ACLS("Phase75CIpcHostSmokeTests")
endif()

message(STATUS "Phase75C targets: Phase75CRuntimeCore, Phase75CHost, Phase75CNavigationBridgeTests, Phase75CIpcHostSmokeTests")





