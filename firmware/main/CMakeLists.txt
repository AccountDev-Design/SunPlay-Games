set(ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)
execute_process(COMMAND git -C ${ROOT} describe --always --dirty --tags
                OUTPUT_VARIABLE GP4_BUILD OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(NOT GP4_BUILD)
  set(GP4_BUILD "sin-git")
endif()
idf_component_register(
  SRCS main.cpp board.cpp
       ${ROOT}/bench/bench_scene.cpp ${ROOT}/bench/report.cpp
       ${ROOT}/core/src/model.cpp ${ROOT}/core/src/human.cpp ${ROOT}/core/src/pose.cpp ${ROOT}/core/src/vehicles.cpp ${ROOT}/core/src/buildings.cpp
       ${ROOT}/core/src/gfx.cpp ${ROOT}/core/src/gfx_raster.cpp ${ROOT}/core/src/pack.cpp ${ROOT}/core/src/hud.cpp
  INCLUDE_DIRS . ${ROOT}/core/include ${ROOT}/bench
  PRIV_REQUIRES esp_lcd esp_driver_ppa esp_driver_gpio esp_driver_i2c esp_driver_ledc esp_psram esp_timer esp_mm
  EMBED_FILES ${ROOT}/firmware/assets/assets.gp4)
target_compile_definitions(${COMPONENT_LIB} PRIVATE GP4_BUILD="${GP4_BUILD}")
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-sign-compare)
