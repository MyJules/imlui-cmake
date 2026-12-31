file(GLOB cmake_modules CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cppm)

add_library(cmake_backend STATIC)
target_sources(cmake_backend PUBLIC FILE_SET CXX_MODULES BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
               FILES ${cmake_modules})
target_link_libraries(cmake_backend PUBLIC imlui::imlui cmake_wrap)
target_compile_definitions(cmake_backend PRIVATE IMLUI_CMAKE_VERSION="${PROJECT_VERSION}")

imlui_set_warnings(cmake_backend)
imlui_set_hardening(cmake_backend)
