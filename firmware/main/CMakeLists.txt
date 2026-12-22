set(ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)
execute_process(COMMAND git -C ${ROOT} describe --always --dirty --tags
                OUTPUT_VARIABLE GP4_BUILD OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT GP4_BUILD)
  set(GP4_BUILD "sin-git")
endif()
file(GLOB_RECURSE JUEGO ${ROOT}/game/*.cpp)
set(CORE props pose gfx gfx_raster pack hud human vehicles buildings model)
list(TRANSFORM CORE PREPEND ${ROOT}/core/src/)
list(TRANSFORM CORE APPEND .cpp)
idf_component_register(
  SRCS main.cpp memoria.cpp usb.cpp ${JUEGO} ${CORE}
  INCLUDE_DIRS . ${ROOT}/core/include ${ROOT}
  PRIV_REQUIRES placa usb usb_host_hid usb_host_msc fatfs vfs nvs_flash esp_psram esp_timer esp_system espcoredump esp_driver_gpio esp_driver_usb_serial_jtag hal)
target_compile_definitions(${COMPONENT_LIB} PRIVATE GP4_BUILD="${GP4_BUILD}")
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-format-truncation)
