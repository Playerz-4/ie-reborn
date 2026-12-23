cmake_minimum_required(VERSION 3.20)
project(RebornPhase73Prototype LANGUAGES CXX)

# Source-only prototype. No registration/install steps.
# Build requires Windows SDK (ole2/ocidl/exdisp). Not built in this session.

set(CMAKE_CXX_STANDARD 17)

add_library(reborn_phase73_bho STATIC
  src/bho/RebornBHO.cpp
)
target_include_directories(reborn_phase73_bho PRIVATE src)

add_library(reborn_phase73_activex STATIC
  src/activex/RebornDocObject.cpp
)
target_include_directories(reborn_phase73_activex PRIVATE src)

add_library(reborn_phase73_host STATIC
  src/bridge/Bridge.cpp
  src/vega_host/VegaHost.cpp
)
target_include_directories(reborn_phase73_host PRIVATE src)
