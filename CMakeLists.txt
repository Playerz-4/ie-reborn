cmake_minimum_required(VERSION 3.21)

# CMake 3.21+ policy compatibility (GitHub runners may use newer CMake).
if(POLICY CMP0219)
  cmake_policy(SET CMP0219 NEW)
endif()

project(IEReborn LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The Chromium Embedded Framework is built against the static C runtime and
# its own CMake macros set MSVC_RUNTIME_LIBRARY to MultiThreaded.  The
# portable libraries of this project are linked into the CEF based targets,
# so they have to use the same runtime.  Setting the default here keeps every
# target - including the test runner - consistent.
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---------------------------------------------------------------------------
# Build options
#
# The portable policy/profile/download/devtools libraries and the unit test
# runner do not depend on Chromium or on Windows, so they can be built and
# tested on any platform and on every commit without downloading the CEF
# distribution.  Only the browser components need the Chromium SDK.
# ---------------------------------------------------------------------------
option(IERB_BUILD_BROWSER "Build the IE/Cef browser components (Windows + CEF)" ON)
option(IERB_BUILD_TESTS   "Build the unit test runner" ON)

if(MSVC)
  add_compile_options(/utf-8 /W3)
else()
  add_compile_options(-Wall -Wextra)
endif()

# Portable, platform independent libraries.
add_subdirectory(Development/Chromium)
add_subdirectory(Development/App)
add_subdirectory(Development/Profiles)
add_subdirectory(Development/Downloads)
add_subdirectory(Development/DevTools)

if(IERB_BUILD_TESTS)
  enable_testing()
  add_subdirectory(Tests)
endif()

if(IERB_BUILD_BROWSER)
  add_subdirectory(Development)
endif()
