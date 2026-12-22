# Activa el ESP-IDF minimo de /opt/esp (sesiones en la nube).  Uso: . tools/idf_env.sh
# En un PC normal usa el export de ESP-IDF o la extension de VS Code.
export IDF_PATH=/opt/esp/esp-idf IDF_TOOLS_PATH=/opt/esp/tools IDF_PYTHON_CHECK_CONSTRAINTS=no IDF_PYTHON_ENV_PATH=/opt/esp/tools/python_env/idf5.5_py3.13_env ESP_IDF_VERSION=5.5 IDF_COMPONENT_MANAGER=0 IDF_CCACHE_ENABLE=0
T=/opt/esp/tools/tools
export PATH=$IDF_PYTHON_ENV_PATH/bin:$(ls -d $T/riscv32-esp-elf/*/riscv32-esp-elf/bin):$(ls -d $T/cmake/*/bin):$(ls -d $T/ninja/*):$IDF_PATH/tools:$PATH
export ESP_ROM_ELF_DIR=$(ls -d $T/esp-rom-elfs/* 2>/dev/null)
