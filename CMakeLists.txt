# Star Wars (STARWARS.CVP): Atari's 1983 Star Wars arcade game on the
# ColecoVision. The cart runs the arcade board (two 6809s, the matrix
# processor, the vector generator, POKEYs, TMS5220: src/sw.c) from the
# user's own ROMs on the card (NEEDS /ARCADE/starwars.zip), and swcv sends
# the vector picture and the sound to the console as the Game Boy kernel's
# lists. RESET goes back to the menu.
#
#   cmake -B build -G Ninja -DPICO_SDK_PATH=$HOME/pico-sdk
#   ninja -C build                      -> build/STARWARS.CVP
#
# Copy STARWARS.CVP into the card's /PLUGINS folder.
cmake_minimum_required(VERSION 3.13)

# the cart's SDK: the copy in sdk/ (sdk/README.md)
set(PARROTCART_SDK ${CMAKE_CURRENT_LIST_DIR}/sdk/firmware/revc)
set(PICO_BOARD_HEADER_DIRS ${PARROTCART_SDK}/cvcart_revc/boards)
set(PICO_BOARD cvcart_revc)
set(PICO_PLATFORM rp2350-arm-s)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
# the USB host: sdk/tinyusb (TinyUSB 0.21 and its fixes since), not the pico-sdk's 0.18
include(${PARROTCART_SDK}/sdk/cvpad_tinyusb.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/cmake/pico_sdk_import.cmake)

project(starwars C CXX ASM)
pico_sdk_init()
include(${PARROTCART_SDK}/sdk/cvplugin.cmake)

# The same source makes the same file, whenever it's built: the compiler's
# __DATE__ and __TIME__ (the build date in the binary info) come from
# SOURCE_DATE_EPOCH, fixed here at the tested build's day, 2026-11-21.
set(BUILD_EPOCH 1795262400)
set(CMAKE_C_COMPILER_LAUNCHER ${CMAKE_COMMAND} -E env SOURCE_DATE_EPOCH=${BUILD_EPOCH})
set(CMAKE_CXX_COMPILER_LAUNCHER ${CMAKE_COMMAND} -E env SOURCE_DATE_EPOCH=${BUILD_EPOCH})

# the kit's lib/ (lib/dips: the settings page), copied here
set(PARROTCART_DIR ${CMAKE_CURRENT_LIST_DIR})

set(OURS src/starwars.c src/swcard.c src/swroms.c src/swzip.c src/sw.c src/swcv.c src/tms5220.c src/swopts.c)
set_source_files_properties(${OURS} PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")
# (the settings' X2212 code runs at the start and on the page: built for size)
set_source_files_properties(src/swopts.c PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Os")

add_executable(starwars ${OURS} ${PARROTCART_SDK}/midihello/vdp.c
               ${PARROTCART_DIR}/lib/dips/dips.c ${PARROTCART_DIR}/lib/dips/dipscard.c)
target_include_directories(starwars PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src ${PARROTCART_SDK}/midihello ${PARROTCART_DIR}/lib)
target_compile_definitions(starwars PRIVATE PICO_PRINTF_SUPPORT_FLOAT=0 PICO_PRINTF_SUPPORT_EXPONENTIAL=0)
cvframes_use(starwars)
cvframes_serve2(starwars)   # core 1's bus loop acts on two samples of the pins that agree (sdk/cvfserve.S)
cvsd_use(starwars)
cvpad_use(starwars)                         # USB game pads: the port is a host
# The USB code at -Os: with the USB pad fix (TinyUSB's RP2 host driver polls
# every interrupt endpoint in software, and the Xbox pads) the plugin no
# longer fit below the launch block at -O3. Only core 0 runs it.
file(GLOB_RECURSE usb_os ${PICO_TINYUSB_PATH}/src/*.c)
foreach(f cvpad.c swpro.c hidpad.c xinput.c)
    list(APPEND usb_os ${PARROTCART_SDK}/sdk/${f})
endforeach()
set_property(SOURCE ${usb_os} APPEND PROPERTY COMPILE_OPTIONS -Os)
pico_enable_stdio_usb(starwars 0)
pico_enable_stdio_uart(starwars 0)
cvcart_plugin(starwars ID parrotcart.starwars NAME "Star Wars" VERSION 0.1.15 BY "Parrot Cart"
              NEEDS /ARCADE/starwars.zip USES usb-host dips ICON src/starwars_icon.txt FILE STARWARS.CVP README CART-README.md)
