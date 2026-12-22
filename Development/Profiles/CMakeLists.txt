# Local browser profile management (portable).

add_library(IERebornProfiles STATIC
  ierb_profiles.h
  ierb_profiles.cpp
)

target_include_directories(IERebornProfiles PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(IERebornProfiles PROPERTIES
  POSITION_INDEPENDENT_CODE ON
)
