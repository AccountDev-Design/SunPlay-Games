# Recursos de LUMBRE.   make -C herramientas -j4 O=CARPETA      (lo llama construir.sh)
#   comun.gp4  modelos y texturas    mundo.bin  el valle, por sectores    campana.bin  los seis episodios    sonido.bin, voces.bin, musica.bin
A := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
R := $(abspath $(A)/../../..)
O ?= $(R)/build/apps/lumbre/datos
F := -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -DGP4_NEON -DGP4_LUZ -I$(R)/core/include -I$(A)/src -I$(A)/herramientas
VPATH := $(A)/herramientas:$(A)/src:$(R)/core/src
objs = $(addprefix $(O)/obj/,$(addsuffix .o,$(1)))
BASE := texturas bake model pack hud
all: $(O)/comun.gp4 $(O)/campana.bin $(O)/voces.bin $(O)/sonido.bin
$(O)/obj/%.o: %.cpp
	@mkdir -p $(O)/obj
	g++ $(F) -MMD -c $< -o $@
$(O)/recursos: $(call objs,recursos personas objetos planos mundo cast $(BASE))
	g++ $^ -o $@ -lz
$(O)/comun.gp4: $(O)/recursos
	$< $@.tmp $(O)/mundo.bin $(O) && mv $@.tmp $@
$(O)/campana.bin: $(A)/herramientas/guion.py $(wildcard $(A)/guion/*.guion) $(A)/src/ops.h $(A)/src/sfx.h $(A)/src/props.h $(A)/src/cast.cpp $(A)/src/anim.cpp $(O)/comun.gp4
	python3 $< $(O)
$(O)/voces.bin: $(A)/herramientas/voz.py $(O)/campana.bin
	python3 $< $(O)
$(O)/sonido.bin: $(A)/herramientas/sonido.py $(A)/src/sfx.h
	python3 $< $(O)
.PHONY: all
-include $(wildcard $(O)/obj/*.d)
