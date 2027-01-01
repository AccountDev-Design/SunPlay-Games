# Recursos del juego: mundo.bin, comun.gp4, coches.bin, interiores.bin, poblacion.bin, interfaz.bin y audio.gp4. Solo rehace lo que cambia.
# Las voces van aparte: voces.sh. Lo que no se cambia se toma tal cual de herramientas/ de GTA VI TSE y de core/.
#   make -C herramientas O=CARPETA_DE_DATOS
R := $(abspath ../../../..)
V := ../../gta-vi-single
O ?= $(R)/build/apps/gta-lima-city/datos
B := $(O)/obj
F := -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -DGP4_NEON -DGP4_VI -DGP4_SJL -DGP4_SKY_ROWS=128 -I. -I../include -I.. -I$(V)/herramientas -I$(V) -I$(R)/core/include -I$(R)
SRC := recursos.cpp compacta.cpp memoria.cpp texturas.cpp personas.cpp interiores.cpp armas.cpp catalog.cpp $(addprefix $(R)/core/src/,bake.cpp model.cpp textures.cpp textures_world.cpp pack.cpp hud.cpp pose.cpp props.cpp gfx.cpp gfx_raster.cpp gear.cpp city.cpp buildings.cpp human.cpp)
OBJ := $(addprefix $(B)/,$(notdir $(SRC:.cpp=.o)))
VPATH := .:$(V)/herramientas:$(R)/core/src:$(V)/game/arsenal:$(V)/src
all: $(O)/mundo.bin $(O)/comun.gp4 $(O)/poblacion.bin $(O)/interfaz.bin $(O)/audio.gp4
$(B)/%.o: %.cpp | $(B)
	g++ $(F) -MMD -MP -c $< -o $@
$(B): ; mkdir -p $@
$(O)/recursos: $(OBJ)
	g++ -pthread $^ -o $@
$(O)/coches.txt: catalogo.py
	python3 $< $@
$(O)/mundo.bin: $(wildcard geo/*.py) geo/generar.sh
	geo/generar.sh $(O)
$(O)/comun.gp4: $(O)/recursos $(O)/mundo.bin $(O)/coches.txt
	$< $(O) $(O)/texturas.ppm
$(O)/poblacion.bin: poblacion.py catalogo.py
	python3 $< $@
$(O)/interfaz.bin: interfaz.py
	python3 $< $@
$(B)/audio_base.gp4: $(R)/tools/audio/make_audio.py $(R)/tools/audio/synth.py | $(B)
	python3 $< $@.tmp && mv $@.tmp $@
$(O)/audio.gp4: $(V)/herramientas/impactos.py $(B)/audio_base.gp4
	python3 $< $(B)/audio_base.gp4 $@.tmp && mv $@.tmp $@
-include $(wildcard $(B)/*.d)
