# Recursos del juego: mundo.bin, comun.gp4, coches.bin, interiores.bin y audio. Solo rehace lo que cambia.
#   make -C herramientas O=CARPETA_DE_DATOS
R := $(abspath ../../../..)
O ?= $(R)/build/apps/gta-vi-single/datos
B := $(O)/obj
F := -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -DGP4_NEON -DGP4_VI -DGP4_SKY_ROWS=128 -I../include -I$(R)/core/include -I$(R) -I..
SRC := recursos.cpp texturas.cpp personas.cpp interiores.cpp $(addprefix $(R)/core/src/,bake.cpp model.cpp textures.cpp textures_world.cpp pack.cpp hud.cpp pose.cpp props.cpp gfx.cpp gfx_raster.cpp gear.cpp city.cpp buildings.cpp human.cpp)
OBJ := $(addprefix $(B)/,$(notdir $(SRC:.cpp=.o)))
VPATH := .:$(R)/core/src
all: $(O)/mundo.bin $(O)/comun.gp4
$(B)/%.o: %.cpp | $(B)
	g++ $(F) -MMD -c $< -o $@
$(B): ; mkdir -p $@
$(O)/recursos: $(OBJ)
	g++ -pthread $^ -o $@
$(O)/coches.txt: catalogo.py
	python3 $< $@
$(O)/mundo.bin: gen_mundo.py red.py catalogo.py
	python3 $< $@ $(O)/mapa.png > $(O)/mundo.txt && tail -6 $(O)/mundo.txt
$(O)/comun.gp4: $(O)/recursos $(O)/mundo.bin $(O)/coches.txt
	$< $(O) $(O)/texturas.ppm
-include $(wildcard $(B)/*.d)
