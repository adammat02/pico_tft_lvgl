# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(tft_lvgl C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

file(GLOB_RECURSE LVGL_SOURCES "lvgl/src/*.c")

add_executable(tft_lvgl
    src/main.c
    ili9341/fonts.c
    ili9341/ili9341.c
    ili9341/ili9341_touch.c
    ${LVGL_SOURCES}
)

pico_set_program_name(tft_lvgl "tft_lvgl")
pico_set_program_version(tft_lvgl "0.1")

# Add LVGL compile definitions
target_compile_definitions(tft_lvgl PRIVATE LV_CONF_INCLUDE_SIMPLE)

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(tft_lvgl 1)
pico_enable_stdio_usb(tft_lvgl 0)

# Add the standard library to the build
target_link_libraries(tft_lvgl
        pico_stdlib)

# Add the standard include files to the build
target_include_directories(tft_lvgl PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        inc
        ili9341
        lvgl
)

# Add any user requested libraries
target_link_libraries(tft_lvgl 
        hardware_spi
        )

pico_add_extra_outputs(tft_lvgl)

