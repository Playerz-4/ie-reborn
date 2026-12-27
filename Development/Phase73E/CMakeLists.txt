cmake_minimum_required(VERSION 3.21)

project(IERebornPhase73E LANGUAGES CXX)

# Phase 7.3E: CEF 156 dependency integration and lifecycle (compile/runtime smoke).
# No browser creation, no navigation, no registry writes.

option(IERBORN_PHASE73E_REQUIRE_CEF "Require CEF package (default ON)" ON)
set(CEF_ROOT "" CACHE PATH "Path to CEF binary distribution root for the target architecture")

if(NOT IERBORN_PHASE73E_REQUIRE_CEF)
  message(FATAL_ERROR "Phase 7.3E requires CEF dependency integration (IERBORN_PHASE73E_REQUIRE_CEF=ON).")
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

# Sandbox must remain enabled for runtime targets. Never use --no-sandbox.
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

# ---- Common compile defs ----
set(PHASE73E_COMMON_DEFS
  NOMINMAX
  WIN32_LEAN_AND_MEAN
  UNICODE
  _UNICODE
)

# ---- E.1 compile-only dependency check (kept) ----
add_executable(Phase73ECefCheck
  src/cef/cef_dependency_check.cpp
)
target_include_directories(Phase73ECefCheck PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(Phase73ECefCheck PRIVATE ${PHASE73E_COMMON_DEFS})
SET_EXECUTABLE_TARGET_PROPERTIES(Phase73ECefCheck)
add_dependencies(Phase73ECefCheck libcef_dll_wrapper)
target_link_libraries(Phase73ECefCheck PRIVATE libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})
COPY_FILES("Phase73ECefCheck" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
COPY_FILES("Phase73ECefCheck" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")
if(USE_SANDBOX)
  SET_LPAC_ACLS("Phase73ECefCheck")
endif()

# ---- E.2 state machine unit tests (no CEF init; no libcef link) ----
add_executable(Phase73ELifecycleStateTests
  tests/lifecycle_state_tests.cpp
  src/cef/CefLifecycleManager.cpp
)
target_include_directories(Phase73ELifecycleStateTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(Phase73ELifecycleStateTests PRIVATE ${PHASE73E_COMMON_DEFS})
if(OS_WINDOWS)
  # Console subsystem for test output.
  set_target_properties(Phase73ELifecycleStateTests PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE")
endif()

# ---- E.2/E.3 host (bootstrap DLL + bootstrap.exe) ----
# Real CEF lifecycle: CefExecuteProcess -> CefInitialize/CefShutdown.
# E.3: real browser instance creation/close smoke (controlled local page only).
# No IE integration, no external navigation, no registry. Sandbox via bootstrap.exe.
add_library(Phase73EHost SHARED
  src/host/Phase73EHostMain.cpp
  src/host/BrowserSmokeTest.cpp
  src/host/BrowserHostWindow.cpp
  src/host/BrowserHostLayout.cpp
  src/host/BrowserHostController.cpp
  src/cef/CefLifecycleManager.cpp
  src/cef/CefRuntime.cpp
  src/browser/CefBrowserInstance.cpp
  src/browser/CefBrowserClient.cpp
  src/browser/CefBrowserDiagnostics.cpp
  src/browser/CefBrowserManager.cpp
  src/navigation/BrowserNavigationController.cpp
  src/bookmarks/BookmarkNavigator.cpp
  src/search/SearchUrl.cpp
  src/search/SearchProvider.cpp
  src/search/SearchProviderManager.cpp
  src/search/OpenSearchParser.cpp
  src/search/SuggestionsParser.cpp
  src/search/SuggestionsDropdownModel.cpp
  src/search/SearchController.cpp
)
target_include_directories(Phase73EHost PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CEF_ROOT})
target_compile_definitions(Phase73EHost PRIVATE ${PHASE73E_COMMON_DEFS})
SET_LIBRARY_TARGET_PROPERTIES(Phase73EHost)
add_dependencies(Phase73EHost libcef_dll_wrapper)
target_link_libraries(Phase73EHost PRIVATE libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS} shell32)
COPY_FILES("Phase73EHost" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CEF_TARGET_OUT_DIR}")
COPY_FILES("Phase73EHost" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CEF_TARGET_OUT_DIR}")
if(USE_SANDBOX)
  # Sandbox is provided by bootstrap.exe; keep ACL helper for consistency.
  SET_LPAC_ACLS("Phase73EHost")
endif()

# Copy bootstrap.exe as the host entry executable (keeps C2-proven sandbox/bootstrap model).
add_custom_command(
  TARGET Phase73EHost POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          "${CEF_BINARY_DIR}/bootstrap.exe"
          "${CEF_TARGET_OUT_DIR}/Phase73EHost.exe"
  VERBATIM
)

# ---- E.3 browser manager unit tests (guards/state; no real browser creation) ----
add_executable(Phase73EBrowserManagerTests
  tests/browser_manager_tests.cpp
  src/browser/CefBrowserInstance.cpp
  src/browser/CefBrowserManager.cpp
  src/browser/CefBrowserClient.cpp
  src/browser/CefBrowserDiagnostics.cpp
)
target_include_directories(Phase73EBrowserManagerTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CEF_ROOT})
target_compile_definitions(Phase73EBrowserManagerTests PRIVATE ${PHASE73E_COMMON_DEFS})
SET_EXECUTABLE_TARGET_PROPERTIES(Phase73EBrowserManagerTests)
add_dependencies(Phase73EBrowserManagerTests libcef_dll_wrapper)
target_link_libraries(Phase73EBrowserManagerTests PRIVATE libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})

# ---- E.5 navigation controller unit tests (guards/URL validation; no real browser creation) ----
add_executable(Phase73ENavigationTests
  tests/navigation_controller_tests.cpp
  src/browser/CefBrowserInstance.cpp
  src/browser/CefBrowserManager.cpp
  src/browser/CefBrowserClient.cpp
  src/browser/CefBrowserDiagnostics.cpp
  src/navigation/BrowserNavigationController.cpp
)
target_include_directories(Phase73ENavigationTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CEF_ROOT})
target_compile_definitions(Phase73ENavigationTests PRIVATE ${PHASE73E_COMMON_DEFS})
SET_EXECUTABLE_TARGET_PROPERTIES(Phase73ENavigationTests)
add_dependencies(Phase73ENavigationTests libcef_dll_wrapper)
target_link_libraries(Phase73ENavigationTests PRIVATE libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})

# ---- E.6 bookmark navigator unit tests (guards/validation; no real browser creation) ----
add_executable(Phase73EBookmarkTests
  tests/bookmark_navigator_tests.cpp
  src/browser/CefBrowserInstance.cpp
  src/browser/CefBrowserManager.cpp
  src/browser/CefBrowserClient.cpp
  src/browser/CefBrowserDiagnostics.cpp
  src/navigation/BrowserNavigationController.cpp
  src/bookmarks/BookmarkNavigator.cpp
)
target_include_directories(Phase73EBookmarkTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CEF_ROOT})
target_compile_definitions(Phase73EBookmarkTests PRIVATE ${PHASE73E_COMMON_DEFS})
SET_EXECUTABLE_TARGET_PROPERTIES(Phase73EBookmarkTests)
add_dependencies(Phase73EBookmarkTests libcef_dll_wrapper)
target_link_libraries(Phase73EBookmarkTests PRIVATE libcef_lib libcef_dll_wrapper ${CEF_STANDARD_LIBS})

# ---- E.4 host layout unit tests (no CEF runtime needed) ----
add_executable(Phase73EHostLayoutTests
  tests/host_layout_tests.cpp
  src/host/BrowserHostLayout.cpp
)
target_include_directories(Phase73EHostLayoutTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(Phase73EHostLayoutTests PRIVATE ${PHASE73E_COMMON_DEFS})
if(OS_WINDOWS)
  set_target_properties(Phase73EHostLayoutTests PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE")
endif()


# ---- 7.4 search URL unit tests ----
add_executable(Phase73ESearchUrlTests
  tests/search_url_tests.cpp
  src/search/SearchUrl.cpp
)
target_include_directories(Phase73ESearchUrlTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(Phase73ESearchUrlTests PRIVATE ${PHASE73E_COMMON_DEFS})
if(OS_WINDOWS)
  set_target_properties(Phase73ESearchUrlTests PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE")
endif()

# ---- 7.4 search provider manager tests ----
add_executable(Phase73ESearchProviderManagerTests
  tests/search_provider_manager_tests.cpp
  src/search/SearchUrl.cpp
  src/search/SearchProvider.cpp
  src/search/SearchProviderManager.cpp
)
target_include_directories(Phase73ESearchProviderManagerTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(Phase73ESearchProviderManagerTests PRIVATE ${PHASE73E_COMMON_DEFS})
if(OS_WINDOWS)
  set_target_properties(Phase73ESearchProviderManagerTests PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE")
endif()
target_link_libraries(Phase73ESearchProviderManagerTests PRIVATE shell32)

# ---- 7.4 OpenSearch parser tests ----
add_executable(Phase73EOpenSearchParserTests
  tests/opensearch_parser_tests.cpp
  src/search/SearchUrl.cpp
  src/search/SearchProvider.cpp
  src/search/OpenSearchParser.cpp
)
target_include_directories(Phase73EOpenSearchParserTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(Phase73EOpenSearchParserTests PRIVATE ${PHASE73E_COMMON_DEFS})
if(OS_WINDOWS)
  set_target_properties(Phase73EOpenSearchParserTests PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE")
endif()

# ---- 7.4 suggestions parser + dropdown model tests ----
add_executable(Phase73ESuggestionsParserTests
  tests/suggestions_parser_tests.cpp
  src/search/SuggestionsParser.cpp
  src/search/SuggestionsDropdownModel.cpp
)
target_include_directories(Phase73ESuggestionsParserTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(Phase73ESuggestionsParserTests PRIVATE ${PHASE73E_COMMON_DEFS})
if(OS_WINDOWS)
  set_target_properties(Phase73ESuggestionsParserTests PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE")
endif()
message(STATUS "Phase73E: targets=Phase73ECefCheck,Phase73ELifecycleStateTests,Phase73EHost arch=${CMAKE_GENERATOR_PLATFORM} cef_root=${CEF_ROOT}")




