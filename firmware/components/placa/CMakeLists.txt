idf_component_register(SRCS board.cpp INCLUDE_DIRS include
  PRIV_REQUIRES esp_lcd esp_driver_ppa esp_driver_gpio esp_driver_i2c esp_driver_i2s esp_driver_ledc esp_timer esp_mm)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -Wall -Wextra -Wno-missing-field-initializers)
