cmake_minimum_required(VERSION 3.16)
project(epd37_host LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(panel "${CMAKE_CURRENT_SOURCE_DIR}/../components/epd37")
set(styles "${CMAKE_CURRENT_SOURCE_DIR}/../components/image_style")
add_library(epd37_raster STATIC "${panel}/epd37_raster.c")
target_include_directories(epd37_raster PUBLIC "${panel}" "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(epd37_styles STATIC
    "${styles}/image_style.c"
    "${styles}/image_style_experimental.c"
    "${styles}/image_style_low_noise.c")
target_include_directories(epd37_styles PUBLIC "${styles}" "../main")
add_executable(epd37_render render.c)
target_link_libraries(epd37_render PRIVATE epd37_raster epd37_styles)
if(MSVC)
    target_compile_options(epd37_styles PRIVATE /fp:strict)
    target_compile_definitions(epd37_render PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(epd37_styles PRIVATE -O2 -fno-fast-math -ffp-contract=off)
    target_link_libraries(epd37_styles PUBLIC m)
endif()

enable_testing()
add_executable(test_styles test_styles.c)
target_link_libraries(test_styles PRIVATE epd37_raster epd37_styles)
add_test(NAME styles-rows-and-input-contracts COMMAND test_styles)
add_executable(test_raster test_raster.c)
target_link_libraries(test_raster PRIVATE epd37_raster)
foreach(case IN ITEMS raster-corners-and-nibble-order raster-all-345600-coordinates
                      raster-invalid-lengths-and-pointers)
    add_test(NAME ${case} COMMAND test_raster ${case})
endforeach()
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/test-output")
add_test(NAME render-all-styles COMMAND epd37_render
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/test-output")
