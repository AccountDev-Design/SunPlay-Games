# LUMBRE en el PC.   make -C sunplay/apps/lumbre/sim -j4 [SAN=1 | TSAN=1]
#   build/lumbre/juego DATOS PARTIDAS ordenes...  (sim/main.cpp)        build/lumbre/pruebas DATOS CARPETA [grupo...]
A := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
R := $(abspath $(A)/../../..)
O ?= $(R)/build/lumbre$(if $(SAN),_san)$(if $(TSAN),_tsan)
comma := ,
F := -std=c++20 -O2 -g -Wall -Wextra -Wno-missing-field-initializers -DGP4_NEON -DGP4_LUZ -I$(R)/core/include -I$(A)/src -I$(A) $(if $(SAN),-fsanitize=address$(comma)undefined -fno-sanitize-recover=undefined) $(if $(TSAN),-fsanitize=thread)
SRC := $(wildcard $(A)/src/*.cpp) $(addprefix $(R)/core/src/,gfx.cpp gfx_raster.cpp pack.cpp pose.cpp hud.cpp)
OBJ := $(addprefix $(O)/,$(notdir $(SRC:.cpp=.o)))
VPATH := $(A)/src:$(R)/core/src:$(A)/sim
all: $(O)/juego $(if $(wildcard $(A)/sim/pruebas.cpp),$(O)/pruebas)
$(O)/juego: $(O)/main.o $(OBJ)
	$(CXX) $(F) $^ -o $@ -lpthread
$(O)/pruebas: $(O)/pruebas.o $(OBJ)
	$(CXX) $(F) $^ -o $@ -lpthread
# La consola entera con el juego dentro. Antes, una vez: python3 sunplay/tools/dependencias.py
#   y make -C sunplay -j4 $PWD/sunplay/../build/sunplay/simulador (con TSAN=1, sunplay_tsan)
#   make consola; build/lumbre/consola CARPETA ordenes...      ordenes en sunplay/sim/main.cpp
SP := $(R)/sunplay
SO := $(R)/sunplay/../build/sunplay$(if $(SAN),_san)$(if $(TSAN),_tsan)
.PHONY: all consola
consola: $(O)/consola
$(O)/consola: $(O)/sp/consola.o $(O)/sp/puerto.o $(OBJ) $(SO)/simulador
	$(CXX) $(F) $(O)/sp/consola.o $(O)/sp/puerto.o $(OBJ) $(SO)/sim/main.o $(SO)/tests/juego_prueba.o $$(find $(SO)/os -name '*.o') $(SO)/liblvgl.a -o $@ -lz -lcrypto -lpthread
$(O)/sp/consola.o: $(A)/sim/consola.cpp
	@mkdir -p $(O)/sp
	$(CXX) $(F) -Wno-volatile -DSUNPLAY=1 -I$(SP) -I$(SP)/sdk/include -MMD -c $< -o $@
$(O)/sp/puerto.o: $(A)/puerto.cpp
	@mkdir -p $(O)/sp
	$(CXX) $(F) -DSUNPLAY=1 -I$(SP)/sdk/include -MMD -c $< -o $@
-include $(wildcard $(O)/sp/*.d)
$(O)/pruebas.o $(O)/main.o: F += -fno-access-control -Wno-class-memaccess
$(O)/%.o: %.cpp
	@mkdir -p $(O)
	$(CXX) $(F) -MMD -c $< -o $@
-include $(wildcard $(O)/*.d)
