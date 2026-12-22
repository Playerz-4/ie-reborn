# Portable navigation / transport security policy.
#
# This library must stay free of Windows and Chromium headers so that the
# exact code that ships in the browser is the code exercised by the tests.

add_library(IERebornPolicy STATIC
  ierb_urlpolicy.h
  ierb_urlpolicy.cpp
)

target_include_directories(IERebornPolicy PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

set_target_properties(IERebornPolicy PROPERTIES
  POSITION_INDEPENDENT_CODE ON
)
