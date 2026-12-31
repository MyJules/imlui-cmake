add_subdirectory(wrap)
add_subdirectory(cmake)

imlui_add_app(imlui_cmake main.cpp
    BACKENDS tui
    SKINS terminal
    FEATURES keyhints
)

target_link_libraries(imlui_cmake PRIVATE cmake_backend)
imlui_set_warnings(imlui_cmake)
imlui_set_hardening(imlui_cmake)

option(IMLUI_CMAKE_STATIC "On Linux the C library is inside the program, which then runs on any distribution" OFF)
if(IMLUI_CMAKE_STATIC)
    target_link_options(imlui_cmake PRIVATE -static-pie)
endif()

imlui_add_resources(imlui_cmake resources/resources.lua NAME cmake_app)
imlui_add_lua_definitions(imlui_cmake ALL LUARC ${PROJECT_SOURCE_DIR})
