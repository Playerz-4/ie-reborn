# Downloads manager (portable).

add_library(IERebornDownloads STATIC
  ierb_downloads.h
  ierb_downloads.cpp
)

target_include_directories(IERebornDownloads PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(IERebornDownloads PROPERTIES
  POSITION_INDEPENDENT_CODE ON
)
