cmake_minimum_required(VERSION 3.20)
project(IERebornPhase753I95 LANGUAGES CXX)
if(NOT WIN32)
  message(FATAL_ERROR "Phase 7.5.3I.9.5 requires Windows.")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(/W4 /WX /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN)

# Reuse existing Phase 7.5 IPC/router/auth implementation (no new protocol).
set(P75 ${CMAKE_CURRENT_SOURCE_DIR}/../Phase75/src)
add_library(Phase753I95IpcCore STATIC
  ${P75}/router/NavigationRouter.cpp
  ${P75}/ipc/IpcProtocol.cpp
  ${P75}/ipc/IpcCrypto.cpp
  ${P75}/ipc/IpcIdentity.cpp
  ${P75}/ipc/NamedPipe.cpp
  ${P75}/ipc/IpcAuth.cpp
  ${P75}/ipc/IpcServer.cpp
  ${P75}/ipc/IpcClient.cpp
  ${P75}/ipc/BhoIpcBridge.cpp
  ${P75}/ipc/IpcBootstrap.cpp
  ${P75}/ipc/CefHostIpcBridge.cpp
)
target_include_directories(Phase753I95IpcCore PUBLIC ${P75} ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(Phase753I95IpcCore PUBLIC advapi32 bcrypt crypt32 ole32 oleaut32 shlwapi uuid user32)

add_executable(RebornIeIpcHostSmoke src/IpcHostSmoke.cpp)
target_link_libraries(RebornIeIpcHostSmoke PRIVATE Phase753I95IpcCore)

add_executable(RebornIeIntegrationAgentI95 src/RebornIeIntegrationAgentI95.cpp)
target_link_libraries(RebornIeIntegrationAgentI95 PRIVATE Phase753I95IpcCore wintrust)

add_executable(Phase753I95ExternalAgentIpcTests ../Phase75/tests/external_agent_ipc_tests.cpp)
target_link_libraries(Phase753I95ExternalAgentIpcTests PRIVATE Phase753I95IpcCore)

add_executable(Phase753I95ExternalAgentIpcRegressionTests ../Phase75/tests/external_agent_ipc_regression_tests.cpp)
target_link_libraries(Phase753I95ExternalAgentIpcRegressionTests PRIVATE Phase753I95IpcCore)

add_executable(Phase753I95IeContentProcessVerificationTests src/ie_content_process_verification_tests.cpp)
target_include_directories(Phase753I95IeContentProcessVerificationTests PRIVATE ${P75} ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(Phase753I95IeContentProcessVerificationTests PRIVATE user32)

message(STATUS "Phase753I95 targets: RebornIeIpcHostSmoke, Phase753I95ExternalAgentIpcTests, Phase753I95IeContentProcessVerificationTests")



