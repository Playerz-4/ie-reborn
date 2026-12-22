# IE Reborn - browser components.
#
# These targets require Windows (ATL, COM) and the Chromium Embedded
# Framework SDK.  The root CMakeLists.txt only descends into this directory
# when IERB_BUILD_BROWSER=ON and CEF_ROOT points at a CEF distribution.

if(NOT CEF_ROOT)
  message(FATAL_ERROR "Set -DCEF_ROOT=<path to CEF binary distribution root>")
endif()

set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CEF_ROOT}/cmake")
find_package(CEF REQUIRED)

if(WIN32 AND NOT USE_ATL)
  message(FATAL_ERROR "IE Reborn requires ATL for the Browser Helper Object.")
endif()

add_compile_definitions(
  UNICODE
  _UNICODE
  _CRT_SECURE_NO_WARNINGS
  _ATL_APARTMENT_THREADED
  CEF_USE_BOOTSTRAP
  CEF_API_VERSION=CEF_API_VERSION_LAST
)

# The pinned Chromium version is compiled into the browser so that the
# application layer can report the engine it is running on without needing
# any Chromium header.  The runtime value is confirmed by the Blink/V8 probe,
# which reports navigator.userAgent.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/Chromium/chromium-version.json" IERB_CHROMIUM_PIN)
string(REGEX MATCH "\"chromium_version\"[^\"]*\"([^\"]+)\"" IERB_CHROMIUM_MATCH "${IERB_CHROMIUM_PIN}")
if(NOT IERB_CHROMIUM_MATCH)
  message(FATAL_ERROR "The Chromium pin file does not define chromium_version.")
endif()
set(IERB_CHROMIUM_VERSION "${CMAKE_MATCH_1}")
message(STATUS "IE Reborn: pinned Chromium version ${IERB_CHROMIUM_VERSION}")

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

# ---------------------------------------------------------------------------
# IE add-in (BHO): loaded inside the authentic iexplore.exe frame.
# ---------------------------------------------------------------------------
add_library(IERebornBHO SHARED
  AddIn/ierb_atl.h
  AddIn/ierb_bho.h
  AddIn/ierb_bho.cpp
  AddIn/ierb_bho.def
  AddIn/ierb_module.cpp
  Browser/ierb_command.h
  Browser/ierb_command.cpp
  Common/ierb_common.h
  Common/ierb_config.h
  Common/ierb_config.cpp
  Common/ierb_guids.h
  Common/ierb_guids.cpp
)
target_include_directories(IERebornBHO PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/AddIn
  ${CMAKE_CURRENT_SOURCE_DIR}/Browser
  ${CMAKE_CURRENT_SOURCE_DIR}/Common
  ${CMAKE_CURRENT_SOURCE_DIR}/Chromium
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
  IERebornPolicy
  delayimp.lib
  ole32.lib oleaut32.lib oleacc.lib user32.lib shell32.lib shlwapi.lib uuid.lib
)

# ---------------------------------------------------------------------------
# Browser host: CEF client DLL loaded by the CEF bootstrap executable.
# ---------------------------------------------------------------------------
add_library(IERebornBrowser SHARED
  App/ierb_app.h
  App/ierb_engine.h
  App/ierb_extensions.h
  App/ierb_session.h
  App/ierb_theme.h
  App/ierb_zip.h
  Browser/ierb_frame.h
  Browser/ierb_frame.cpp
  Browser/ierb_cefengine.h
  Browser/ierb_cefengine.cpp
  Browser/ierb_host.h
  Browser/ierb_host.cpp
  Browser/ierb_host_win.cpp
  Common/ierb_common.h
  Common/ierb_config.h
  Common/ierb_config.cpp
  Interface/ierb_dialogs.h
  Interface/ierb_dialogs.cpp
)
target_include_directories(IERebornBrowser PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/App
  ${CMAKE_CURRENT_SOURCE_DIR}/Browser
  ${CMAKE_CURRENT_SOURCE_DIR}/Common
  ${CMAKE_CURRENT_SOURCE_DIR}/Chromium
  ${CMAKE_CURRENT_SOURCE_DIR}/Interface
  ${CMAKE_CURRENT_SOURCE_DIR}/Profiles
  ${CMAKE_CURRENT_SOURCE_DIR}/Downloads
  ${CMAKE_CURRENT_SOURCE_DIR}/DevTools
)
target_compile_definitions(IERebornBrowser PRIVATE
  IERB_CHROMIUM_VERSION="${IERB_CHROMIUM_VERSION}"
)
target_link_libraries(IERebornBrowser
  IERebornApp
  IERebornPolicy
  IERebornProfiles
  IERebornDownloads
  IERebornDevTools
  libcef_lib
  libcef_dll_wrapper
  ${CEF_STANDARD_LIBS}
  advapi32.lib comctl32.lib comdlg32.lib shell32.lib ole32.lib user32.lib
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

COPY_SINGLE_FILE(IERebornBrowser
  "${CEF_BINARY_DIR_FWD}/bootstrap.exe"
  "${IERB_OUT_DIR}/IERebornBrowser.exe"
)
COPY_FILES("IERebornBrowser" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR_FWD}" "${IERB_OUT_DIR}")
COPY_FILES("IERebornBrowser" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR_FWD}" "${IERB_OUT_DIR}")

if(USE_SANDBOX)
  SET_LPAC_ACLS("IERebornBrowser")
endif()
