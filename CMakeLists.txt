# Rubik's Solver - Pico build (solve logic only, driven over USB serial)

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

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
set(PICO_BOARD pico_w CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(RubiksSolver C CXX ASM)

pico_sdk_init()

# ====================================================================================
# TFT screen: ST7735 library from lab code 
# ====================================================================================
add_library(st7735 STATIC
    lib/st7735/src/ST7735_TFT.c
    lib/st7735/src/hw.c
)
target_include_directories(st7735 PUBLIC ${CMAKE_CURRENT_LIST_DIR}/lib/st7735/include)
target_link_libraries(st7735 PUBLIC pico_stdlib hardware_spi)
target_compile_definitions(st7735 PUBLIC
    SPI_TFT_PORT=spi1
    SPI_TFT_SCK=10
    SPI_TFT_TX=11
    SPI_TFT_CS=9
    SPI_TFT_DC=13
    SPI_TFT_RST=12
    TFT_ENABLE_BLACK
    TFT_ENABLE_RESET
    TFT_ENABLE_TEXT
    TFT_ENABLE_SHAPES
)

add_executable(RubiksSolver
    src/main.c
    src/cube.c
    src/coords.c
    src/solver.c        # includes the generated lookup tables (src/thistle_tables.h)
    src/display.c       # TFT drawing
    src/motion.c        # placeholder
)

# Tells main.c to use the Pico's USB serial and timer instead of the PC's.
target_compile_definitions(RubiksSolver PRIVATE PICO_BUILD=1)

target_include_directories(RubiksSolver PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src)

pico_set_program_name(RubiksSolver "RubiksSolver")
pico_set_program_version(RubiksSolver "1.0")

# The console runs over USB serial, so the Pico only needs its USB cable.
pico_enable_stdio_uart(RubiksSolver 0)
pico_enable_stdio_usb(RubiksSolver 1)

target_link_libraries(RubiksSolver pico_stdlib st7735)

pico_add_extra_outputs(RubiksSolver)
