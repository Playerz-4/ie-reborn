cmake_minimum_required(VERSION 3.20)
project(IERebornPhase75 LANGUAGES CXX)

if(NOT WIN32)
  message(FATAL_ERROR "Phase 7.5 builds require Windows.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(/W4 /WX /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN)

add_library(Phase75IpcCore STATIC
  src/router/NavigationRouter.cpp
  src/ipc/IpcProtocol.cpp
  src/ipc/IpcCrypto.cpp
  src/ipc/IpcIdentity.cpp
  src/ipc/NamedPipe.cpp
  src/ipc/IpcAuth.cpp
  src/ipc/IpcServer.cpp
  src/ipc/IpcClient.cpp
  src/ipc/BhoIpcBridge.cpp
  src/ipc/IpcBootstrap.cpp
  src/ipc/CefHostIpcBridge.cpp
)
target_include_directories(Phase75IpcCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(Phase75IpcCore PUBLIC advapi32 bcrypt crypt32 ole32 oleaut32 shlwapi uuid)

add_library(Phase75BhoSkeleton SHARED
  src/bho/RebornBHO.cpp
  src/bho/RebornEventSink.cpp
  src/bho/ClassFactory.cpp
  src/bho/BhoExports.cpp
  src/bho/Phase75BhoSkeleton.def
)
target_include_directories(Phase75BhoSkeleton PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(Phase75BhoSkeleton PRIVATE Phase75IpcCore)

add_executable(Phase75BhoTests
  tests/bho_skeleton_tests.cpp
  src/bho/RebornBHO.cpp
  src/bho/RebornEventSink.cpp
  src/bho/ClassFactory.cpp
)
target_include_directories(Phase75BhoTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(Phase75BhoTests PRIVATE Phase75IpcCore)

add_executable(Phase75NavigationRouterTests
  tests/navigation_router_tests.cpp
)
target_include_directories(Phase75NavigationRouterTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(Phase75NavigationRouterTests PRIVATE Phase75IpcCore)

add_executable(Phase75BhoEventSinkTests
  tests/bho_event_sink_tests.cpp
  src/bho/RebornBHO.cpp
  src/bho/RebornEventSink.cpp
  src/bho/ClassFactory.cpp
)
target_include_directories(Phase75BhoEventSinkTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(Phase75BhoEventSinkTests PRIVATE Phase75IpcCore)

add_executable(Phase75IpcProtocolTests tests/ipc_protocol_tests.cpp)
target_link_libraries(Phase75IpcProtocolTests PRIVATE Phase75IpcCore)

add_executable(Phase75IpcNamedPipeTests tests/ipc_named_pipe_tests.cpp)
target_link_libraries(Phase75IpcNamedPipeTests PRIVATE Phase75IpcCore)

add_executable(Phase75IpcAuthTests tests/ipc_auth_tests.cpp)
target_link_libraries(Phase75IpcAuthTests PRIVATE Phase75IpcCore)

add_executable(Phase75IpcNavigationTests
  tests/ipc_navigation_tests.cpp
  src/bho/RebornBHO.cpp
  src/bho/RebornEventSink.cpp
  src/bho/ClassFactory.cpp
)
target_link_libraries(Phase75IpcNavigationTests PRIVATE Phase75IpcCore)

add_executable(Phase75ExternalAgentIpcTests tests/external_agent_ipc_tests.cpp)
target_link_libraries(Phase75ExternalAgentIpcTests PRIVATE Phase75IpcCore)

add_executable(Phase75ExternalAgentIpcRegressionTests tests/external_agent_ipc_regression_tests.cpp)
target_link_libraries(Phase75ExternalAgentIpcRegressionTests PRIVATE Phase75IpcCore)

add_executable(Phase75IpcHeartbeatTests tests/ipc_heartbeat_tests.cpp)
target_link_libraries(Phase75IpcHeartbeatTests PRIVATE Phase75IpcCore)

# Registration-free COM activation feasibility test (no registry writes).
# Proves the DLL can be activated via activation-context manifest in a client
# process; does NOT prove IE/BHO host discovery without registration.
add_executable(Phase75RegFreeComTests tests/regfree_com_tests.cpp)
target_include_directories(Phase75RegFreeComTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(Phase75RegFreeComTests PRIVATE ole32 oleaut32 uuid)

message(STATUS "Phase75 targets: Phase75BhoSkeleton, Phase75BhoTests, Phase75NavigationRouterTests, Phase75BhoEventSinkTests, Phase75IpcProtocolTests, Phase75IpcNamedPipeTests, Phase75IpcAuthTests, Phase75IpcNavigationTests, Phase75RegFreeComTests")




# Phase 7.5.3I: ATL-based BHO + separate ActiveX DocObject (clean-room).
option(PHASE75_BUILD_ATL_IE_INTEGRATION "Build Phase 7.5.3I ATL BHO + DocObject" OFF)
if(PHASE75_BUILD_ATL_IE_INTEGRATION)
  add_library(Phase75AtlIeIntegration SHARED
    src/atl/AtlBho.cpp
    src/atl/AtlDocObject.cpp
    src/atl/AtlModule.cpp
    src/atl/Phase75AtlIeIntegration.def
  )
  target_include_directories(Phase75AtlIeIntegration PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  target_link_libraries(Phase75AtlIeIntegration PRIVATE Phase75IpcCore)
  # ATL automatic namespace enabled for simplicity
endif()



# Phase 7.5.3I.2 registry-independent ATL class factory diagnostic (no registration)
if(PHASE75_BUILD_ATL_IE_INTEGRATION)
  if(NOT TARGET Phase75AtlClassFactoryDiag)
    add_executable(Phase75AtlClassFactoryDiag tests/atl_class_factory_diag.cpp)
    target_link_libraries(Phase75AtlClassFactoryDiag PRIVATE ole32)
    target_compile_definitions(Phase75AtlClassFactoryDiag PRIVATE UNICODE _UNICODE)
  endif()
endif()


