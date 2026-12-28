# Recursos del juego: mundo.bin, comun.gp4, coches.bin, interiores.bin, interfaz.bin y audio.gp4. Solo rehace lo que cambia.
# Las voces (voces.bin) van aparte: voces.sh.
#   make -C herramientas O=CARPETA_DE_DATOS
R := $(abspath ../../../..)
O ?= $(R)/build/apps/gta-vi-single/datos
B := $(O)/obj
F := -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -DGP4_NEON -DGP4_VI -DGP4_SKY_ROWS=128 -I../include -I$(R)/core/include -I$(R) -I..
SRC := recursos.cpp compacta.cpp memoria.cpp texturas.cpp personas.cpp interiores.cpp armas.cpp ../game/arsenal/catalog.cpp $(addprefix $(R)/core/src/,bake.cpp model.cpp textures.cpp textures_world.cpp pack.cpp hud.cpp pose.cpp props.cpp gfx.cpp gfx_raster.cpp gear.cpp city.cpp buildings.cpp human.cpp)
OBJ := $(addprefix $(B)/,$(notdir $(SRC:.cpp=.o)))
VPATH := .:$(R)/core/src:../game/arsenal:../src
all: $(O)/mundo.bin $(O)/comun.gp4 $(O)/interfaz.bin $(O)/audio.gp4
$(B)/%.o: %.cpp | $(B)
	g++ $(F) -MMD -c $< -o $@
$(B): ; mkdir -p $@
$(O)/recursos: $(OBJ)
	g++ -pthread $^ -o $@
$(O)/coches.txt: catalogo.py
	python3 $< $@
$(O)/mundo.bin: gen_mundo.py red.py catalogo.py poblacion.py ../game/gameplay/missions_data.cpp
	python3 $< $@ $(O)/mapa.png > $(O)/mundo.txt && tail -28 $(O)/mundo.txt
$(O)/comun.gp4: $(O)/recursos $(O)/mundo.bin $(O)/coches.txt
	$< $(O) $(O)/texturas.ppm
$(O)/interfaz.bin: interfaz.py
	python3 $< $@
$(B)/audio_base.gp4: $(R)/tools/audio/make_audio.py $(R)/tools/audio/synth.py | $(B)
	python3 $< $@.tmp && mv $@.tmp $@
$(O)/audio.gp4: impactos.py $(B)/audio_base.gp4
	python3 $< $(B)/audio_base.gp4 $@.tmp && mv $@.tmp $@
-include $(wildcard $(B)/*.d)
