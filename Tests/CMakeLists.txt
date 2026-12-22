# Unit test runner.
#
# The runner is intentionally free of Windows and Chromium dependencies so it
# can be executed on the developer machine and on every GitHub Actions runner
# without downloading the Chromium SDK.

add_executable(IERebornTests
  unit/ierb_test.h
  unit/test_main.cpp
  unit/test_urlpolicy.cpp
  unit/test_profiles.cpp
  unit/test_downloads.cpp
  unit/test_devtools.cpp
  unit/test_app.cpp
  unit/test_extensions.cpp
)

target_include_directories(IERebornTests PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/unit
  ${CMAKE_SOURCE_DIR}/Development/App
  ${CMAKE_SOURCE_DIR}/Development/Chromium
  ${CMAKE_SOURCE_DIR}/Development/Profiles
  ${CMAKE_SOURCE_DIR}/Development/Downloads
  ${CMAKE_SOURCE_DIR}/Development/DevTools
)

target_link_libraries(IERebornTests PRIVATE
  IERebornApp
  IERebornPolicy
  IERebornProfiles
  IERebornDownloads
  IERebornDevTools
)

set_target_properties(IERebornTests PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests"
)

add_test(NAME ierb_unit_tests COMMAND IERebornTests)
