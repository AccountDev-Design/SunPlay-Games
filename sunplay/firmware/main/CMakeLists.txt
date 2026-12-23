set(SP ${CMAKE_CURRENT_LIST_DIR}/../..)
file(GLOB_RECURSE OS ${SP}/os/*.cpp)
list(FILTER OS EXCLUDE REGEX "/os/port/")
file(GLOB GEN ${SP}/os/ui/gen/*.c)
idf_component_register(
  SRCS main.cpp hal.cpp port.cpp drives.cpp wifi.cpp ${OS} ${GEN} ${SP}/os/ui/gen/recursos.S
  LDFRAGMENTS linker.lf
  INCLUDE_DIRS . ${SP} ${SP}/sdk/include
  PRIV_REQUIRES placa lvgl usb usb_host_hid usb_host_msc fatfs vfs wear_levelling nvs_flash app_update esp_partition spi_flash esp_psram esp_timer esp_system
                espcoredump esp_mm esp_driver_gpio esp_driver_sdmmc sdmmc esp_adc esp_app_format esp_rom hal mbedtls esp_http_client esp-tls esp_netif esp_event esp_wifi
                esp_wifi_remote esp_hosted lwip)
# Servidor de la tienda y clave de firma: opcionales, al compilar.
#   idf.py -DSUNPLAY_STORE_URL=https://... -DSUNPLAY_PUBLIC_KEY=<128 letras hexadecimales> build
if(SUNPLAY_STORE_URL)
  set_source_files_properties(${SP}/os/system/system.cpp PROPERTIES COMPILE_DEFINITIONS "SUNPLAY_STORE_URL=\"${SUNPLAY_STORE_URL}\"")
endif()
if(SUNPLAY_PUBLIC_KEY)
  set_source_files_properties(main.cpp PROPERTIES COMPILE_DEFINITIONS "SUNPLAY_PUBLIC_KEY=\"${SUNPLAY_PUBLIC_KEY}\"")
endif()
set_source_files_properties(${SP}/os/ui/gen/recursos.S PROPERTIES COMPILE_OPTIONS "-I${SP}/os/ui/gen" OBJECT_DEPENDS ${SP}/os/ui/gen/recursos.bin)
set_source_files_properties(${GEN} PROPERTIES COMPILE_OPTIONS "-w")
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare -Wno-format-truncation $<$<COMPILE_LANGUAGE:CXX>:-Wno-deprecated-enum-enum-conversion>)
# ESP-Hosted se arranca solo antes de app_main; aqui se retrasa hasta que se enciende el Wi-Fi (wifi.cpp).
target_link_options(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_hosted_init")
