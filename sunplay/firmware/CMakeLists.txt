cmake_minimum_required(VERSION 3.16)
# Firmware de SunPlay OS para GUITION JC4880P443C_I_W_Y (docs/HARDWARE_TARGET.md).
# Antes de la primera compilacion: python sunplay/tools/dependencias.py
set(SP ${CMAKE_CURRENT_LIST_DIR}/..)
if(NOT EXISTS ${SP}/third_party/lvgl/lvgl.h)
  message(FATAL_ERROR "Faltan las bibliotecas. Ejecuta antes: python sunplay/tools/dependencias.py")
endif()
# Pantalla, USB, HID y discos son los mismos componentes que ya usa GTA Retro P4.
set(EXTRA_COMPONENT_DIRS ${SP}/../firmware/components ${SP}/third_party/esp_hosted ${SP}/third_party/esp_wifi_remote)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
set(COMPONENTS main)
project(sunplay_os)
