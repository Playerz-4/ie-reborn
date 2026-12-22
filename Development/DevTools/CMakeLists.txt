# Chromium DevTools integration policy (portable).

add_library(IERebornDevTools STATIC
  ierb_devtools.h
  ierb_devtools.cpp
)

target_include_directories(IERebornDevTools PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(IERebornDevTools PROPERTIES
  POSITION_INDEPENDENT_CODE ON
)
