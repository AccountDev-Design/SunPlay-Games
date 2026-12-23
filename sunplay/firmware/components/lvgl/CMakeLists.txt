# LVGL 9.3 descargado por tools/dependencias.py, con la configuracion de os/ui/lv_conf.h (sin Kconfig).
set(SP ${CMAKE_CURRENT_LIST_DIR}/../../..)
file(GLOB_RECURSE SRC ${SP}/third_party/lvgl/src/*.c)
list(FILTER SRC EXCLUDE REGEX "/drivers/|/libs/(thorvg|ffmpeg|freetype|FT800|gstreamer|gltf|rlottie|libpng|libjpeg)|draw/(nxp|renesas|vg_lite|sdl|opengles|eve|dma2d|espressif)|/others/")
idf_component_register(SRCS ${SRC} INCLUDE_DIRS ${SP}/third_party/lvgl ${SP}/os/ui PRIV_REQUIRES)
target_compile_definitions(${COMPONENT_LIB} PUBLIC LV_CONF_INCLUDE_SIMPLE)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -w)
