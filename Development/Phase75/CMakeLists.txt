cmake_minimum_required(VERSION 3.20)
project(IERebornPhase75 LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "Phase 7.5 builds require Windows.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(/W4 /WX /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN)

add_library(Phase75BhoSkeleton SHARED
  src/bho/RebornBHO.cpp
  src/bho/RebornEventSink.cpp
  src/bho/ClassFactory.cpp
  src/bho/BhoExports.cpp
  src/bho/Phase75BhoSkeleton.def
  src/router/NavigationRouter.cpp
)
target_include_directories(Phase75BhoSkeleton PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(Phase75BhoSkeleton PRIVATE ole32 oleaut32 shlwapi uuid)

add_executable(Phase75BhoTests
  tests/bho_skeleton_tests.cpp
  src/bho/RebornBHO.cpp
  src/bho/RebornEventSink.cpp
  src/bho/ClassFactory.cpp
  src/router/NavigationRouter.cpp
)
target_include_directories(Phase75BhoTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(Phase75BhoTests PRIVATE ole32 oleaut32 shlwapi uuid)

add_executable(Phase75NavigationRouterTests
  tests/navigation_router_tests.cpp
  src/router/NavigationRouter.cpp
)
target_include_directories(Phase75NavigationRouterTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(Phase75BhoEventSinkTests
  tests/bho_event_sink_tests.cpp
  src/bho/RebornBHO.cpp
  src/bho/RebornEventSink.cpp
  src/bho/ClassFactory.cpp
  src/router/NavigationRouter.cpp
)
target_include_directories(Phase75BhoEventSinkTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(Phase75BhoEventSinkTests PRIVATE ole32 oleaut32 shlwapi uuid)

message(STATUS "Phase75 targets: Phase75BhoSkeleton, Phase75BhoTests, Phase75NavigationRouterTests, Phase75BhoEventSinkTests")