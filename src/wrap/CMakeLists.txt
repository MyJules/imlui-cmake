file(GLOB wrap_modules CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cppm)

add_library(cmake_wrap STATIC)
target_sources(cmake_wrap PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
               FILES ${wrap_modules})
target_link_libraries(cmake_wrap PUBLIC imlui::imlui)

imlui_set_warnings(cmake_wrap)
imlui_set_hardening(cmake_wrap)
