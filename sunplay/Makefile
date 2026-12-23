# SunPlay OS en el PC.   make -C sunplay -j4 [SAN=1 | TSAN=1]
#   make pruebas [GRUPOS="base juego"]   compila y pasa las pruebas del sistema
#   build/sunplay/consola CARPETA ordenes...    la consola con GTA Retro P4; ordenes en sim/main.cpp
R := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
comma := ,
OUT ?= $(R)/../build/sunplay$(if $(SAN),_san)$(if $(TSAN),_tsan)
F := -std=c++20 -O2 -g -Wall -Wextra -Wno-missing-field-initializers -Wno-volatile -I$(R) -I$(R)/sdk/include
F += $(if $(SAN),-fsanitize=address$(comma)undefined -fno-sanitize-recover=undefined) $(if $(TSAN),-fsanitize=thread)
OS := $(shell cd $(R) && find os -name '*.cpp' -not -path 'os/ui/*')
OBJ := $(OS:%.cpp=$(OUT)/%.o)
WRAP := $(foreach f,write rename unlink rmdir mkdir open,-Wl$(comma)--wrap=$(f))
LV := $(shell cd $(R) && find third_party/lvgl/src -name '*.c' 2>/dev/null | grep -vE '/drivers/|/libs/(thorvg|ffmpeg|freetype|FT800|gstreamer|gltf|rlottie|libpng|libjpeg)|draw/(nxp|renesas|vg_lite|sdl|opengles|eve|dma2d|espressif)|/others/')
UI := $(shell cd $(R) && find os/ui -name '*.cpp' -o -path 'os/ui/*' -name '*.c')
LVF := -DLV_CONF_INCLUDE_SIMPLE -I$(R)/os/ui -I$(R)/third_party/lvgl
LIBLV := $(OUT)/liblvgl.a
UIOBJ := $(patsubst %.cpp,$(OUT)/%.o,$(filter %.cpp,$(UI))) $(patsubst %.c,$(OUT)/%.o,$(filter %.c,$(UI))) $(OUT)/os/ui/gen/recursos_bin.o
all: $(OUT)/pruebas $(OUT)/interfaz $(OUT)/simulador $(OUT)/consola
$(OUT)/interfaz: $(OUT)/tests/interfaz.o $(OUT)/tests/juego_prueba.o $(OBJ) $(UIOBJ) $(LIBLV)
	$(CXX) $(F) $^ -o $@ -lz -lcrypto -lpthread
$(OUT)/simulador: $(OUT)/sim/main.o $(OUT)/sim/juegos_vacio.o $(OUT)/tests/juego_prueba.o $(OBJ) $(UIOBJ) $(EXTRA) $(LIBLV)
	$(CXX) $(F) $^ -o $@ -lz -lcrypto -lpthread
# El mismo simulador con GTA Retro P4 dentro (apps/gta-retro-p4 y las carpetas del juego)
G := $(R)/..
GTA := $(shell cd $(G) && ls core/src/gfx.cpp core/src/gfx_raster.cpp core/src/pack.cpp core/src/hud.cpp core/src/pose.cpp core/src/props.cpp core/src/vehicles.cpp core/src/model.cpp core/src/buildings.cpp core/src/human.cpp game/*.cpp game/*/*.cpp | grep -vE 'posix_fs|input_hid|remote.cpp')
$(OUT)/consola: $(OUT)/sim/main.o $(OUT)/sim/gta.o $(OUT)/tests/juego_prueba.o $(OBJ) $(UIOBJ) $(LIBLV) $(OUT)/gta/puerto.o $(GTA:%.cpp=$(OUT)/gta/%.o)
	$(CXX) $(F) $^ -o $@ -lz -lcrypto -lpthread
$(OUT)/gta/puerto.o: $(R)/apps/gta-retro-p4/puerto.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(F) -w -DSUNPLAY=1 -DGP4_VERSION='"1.0.0"' -I$(G) -I$(G)/core/include -MMD -c $< -o $@
$(OUT)/gta/%.o: $(G)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(F) -w -march=native -DSUNPLAY=1 -I$(G) -I$(G)/core/include -MMD -c $< -o $@
$(LIBLV): $(LV:%.c=$(OUT)/%.o)
	@rm -f $@; $(AR) rcs $@ $^
$(OUT)/%.o: $(R)/%.c $(R)/os/ui/lv_conf.h
	@mkdir -p $(dir $@)
	$(CC) -O2 -g -w $(filter -fsanitize%,$(F)) $(LVF) -MMD -c $< -o $@
$(OUT)/os/ui/gen/recursos_bin.o: $(R)/os/ui/gen/recursos.S $(R)/os/ui/gen/recursos.bin
	@mkdir -p $(dir $@)
	$(CC) -I$(R)/os/ui/gen -c $< -o $@
$(OUT)/os/ui/%.o $(OUT)/sim/%.o $(OUT)/tests/interfaz.o: F += $(LVF)
$(OUT)/pruebas: $(OUT)/tests/pruebas.o $(OUT)/tests/juego_prueba.o $(OBJ)
	$(CXX) $(F) $^ -o $@ $(WRAP) -lz -lcrypto -lpthread
$(OUT)/%.o: $(R)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(F) -MMD -c $< -o $@
$(OUT)/t/juego.spg: $(R)/tests/preparar.py $(R)/tools/spg.py $(R)/tests/spx/modulo.cpp $(R)/sdk/crt/crt.cpp $(R)/sdk/include/sunplay/api.h
	@mkdir -p $(OUT)/t
	$(R)/sdk/compilar.sh $(OUT)/t/m.spx $(OUT)/t/o $(R)/tests/spx/modulo.cpp
	python3 $(R)/tests/preparar.py $(OUT)/t $(OUT)/t/m.spx
TODAS := base paquetes instalacion cortes unidades partidas formatos mandos juego estabilidad recuperacion actualizacion tienda red arranque teclado raton recorrido colgado seguro memoria
pruebas: $(OUT)/pruebas $(OUT)/interfaz $(OUT)/t/juego.spg
	@cd $(OUT)/t && echo $(or $(GRUPOS),$(TODAS)) | tr ' ' '\n' | xargs -P 4 -I{} sh -c \
	  'case {} in arranque|teclado|raton|recorrido|colgado|seguro|memoria) p=interfaz;; *) p=pruebas;; esac; ../$$p {} > {}.txt 2>&1; r=$$?; grep -vE "el sistema devuelve|^[0-9]+ bien" {}.txt | tail -30; exit $$r'
.PHONY: all pruebas
.SECONDARY:
-include $(shell find $(OUT) -name '*.d' 2>/dev/null)
