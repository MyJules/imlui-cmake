add_library(cmake_testing STATIC)
target_sources(cmake_testing PUBLIC FILE_SET CXX_MODULES FILES cmake_testing.cppm)
target_link_libraries(cmake_testing PUBLIC cmake_backend)
imlui_set_warnings(cmake_testing)
imlui_set_hardening(cmake_testing)

foreach(name text presets output files program)
    add_executable(cmake_${name}_tests ${name}_test.cpp)
    target_link_libraries(cmake_${name}_tests PRIVATE cmake_testing)
    imlui_set_skins(cmake_${name}_tests none)
    imlui_set_warnings(cmake_${name}_tests)
    imlui_set_hardening(cmake_${name}_tests)
    add_test(NAME cmake.${name} COMMAND cmake_${name}_tests)
    set_tests_properties(cmake.${name} PROPERTIES TIMEOUT 600)
endforeach()

add_subdirectory(ui)

add_test(NAME cli COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:imlui_cmake>
         -DFILE=${CMAKE_CURRENT_SOURCE_DIR}/cli_test.cmake "-DMISSING=${CMAKE_CURRENT_BINARY_DIR}/no such folder"
         -P ${CMAKE_CURRENT_SOURCE_DIR}/cli_test.cmake)
set_tests_properties(cli PROPERTIES TIMEOUT 300)
if(WIN32)
    add_test(NAME cli_no_window COMMAND powershell -NoProfile -ExecutionPolicy Bypass
             -File ${CMAKE_CURRENT_SOURCE_DIR}/cli_no_window_test.ps1 $<TARGET_FILE:imlui_cmake>
             "${CMAKE_CURRENT_BINARY_DIR}/no such folder")
    set_tests_properties(cli_no_window PROPERTIES TIMEOUT 300)
endif()
