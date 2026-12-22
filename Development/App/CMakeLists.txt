# IE Reborn - the application layer.
#
# This library is the part of IE Reborn that is not Chromium: the tab model,
# the navigation rules, the favourites, the themes, the extensions and the
# observable session state.
#
# It is deliberately free of Windows and Chromium headers so that:
#
#   * the rules can be unit tested on every platform and on every commit,
#   * the separation between "the browser" and "the content engine" is a
#     compile time fact rather than a convention.

add_library(IERebornApp STATIC
  ierb_app.h
  ierb_app.cpp
  ierb_engine.h
  ierb_extensions.h
  ierb_extensions.cpp
  ierb_session.h
  ierb_session.cpp
  ierb_text.h
  ierb_text.cpp
  ierb_theme.h
  ierb_theme.cpp
  ierb_zip.h
  ierb_zip.cpp
)

target_include_directories(IERebornApp PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(IERebornApp PUBLIC
  IERebornPolicy
)

set_target_properties(IERebornApp PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/app"
)
