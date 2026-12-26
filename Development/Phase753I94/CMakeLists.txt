cmake_minimum_required(VERSION 3.20)
project(IERebornPhase753I94 LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "Phase 7.5.3I.9.4 requires Windows.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(/W4 /WX /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN)

add_executable(RebornIeIntegrationAgent
  src/IntegrationAgent/main.cpp
)
target_include_directories(RebornIeIntegrationAgent PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(RebornIeIntegrationAgent PRIVATE ole32 oleaut32 shlwapi advapi32 uuid)

# Small compile-only/static sanity test: validates event/header contracts.
add_executable(Phase753I94ContractsTests
  tests/contracts_tests.cpp
)
target_include_directories(Phase753I94ContractsTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

message(STATUS "Phase753I94 targets: RebornIeIntegrationAgent, Phase753I94ContractsTests")
