cmake_minimum_required(VERSION 3.20)
project(RebornPhase73Prototype LANGUAGES CXX)

# Phase 7.3C.1+: compile/package COM DLLs (no registration, no install).
# Phase 7.3D: source-level Vega host/process/lifecycle interfaces + tests.
# Build requires Windows SDK (ole2/ocidl/exdisp). GitHub Actions Windows/MSVC.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(RebornBHO SHARED
  src/bho/RebornBHO.cpp
  src/bho/BhoComServer.cpp
  src/common/ComModule.cpp
  src/bho/RebornBHO.def
)
target_include_directories(RebornBHO PRIVATE src)
target_link_libraries(RebornBHO PRIVATE ole32 oleaut32 uuid advapi32 shlwapi user32)

add_library(RebornDocObject SHARED
  src/activex/RebornDocObject.cpp
  src/activex/DocObjectComServer.cpp
  src/common/ComModule.cpp
  src/activex/RebornDocObject.def
)
target_include_directories(RebornDocObject PRIVATE src)
target_link_libraries(RebornDocObject PRIVATE ole32 oleaut32 uuid advapi32 shlwapi user32 gdi32)

add_library(reborn_phase73_host STATIC
  src/bridge/Bridge.cpp
  src/vega_host/VegaHost.cpp
  src/vega_host/VegaProcess.cpp
)
target_include_directories(reborn_phase73_host PRIVATE src)
target_compile_definitions(reborn_phase73_host PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)

add_executable(Phase73RegTest
  src/tools/Phase73RegTest.cpp
  src/common/ComModule.cpp
)
target_include_directories(Phase73RegTest PRIVATE src)
target_link_libraries(Phase73RegTest PRIVATE ole32 advapi32)

# Source-level host lifecycle tests (no renderer launch, no registry writes).
add_executable(Phase73HostTests
  tests/host_tests.cpp
)
target_include_directories(Phase73HostTests PRIVATE src)
target_link_libraries(Phase73HostTests PRIVATE reborn_phase73_host)
target_compile_definitions(Phase73HostTests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
