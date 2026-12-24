# NEON REQUIEM en el PC.   make -C sunplay/apps/neon-requiem/sim -j4 [SAN=1]
#   build/neon/juego DATOS PARTIDAS ordenes...     (sim/main.cpp)      build/neon/pruebas DATOS CARPETA [grupo...]
A := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
R := $(abspath $(A)/../../..)
O ?= $(R)/build/neon$(if $(SAN),_san)
comma := ,
F := -std=c++20 -O2 -g -Wall -Wextra -Wno-missing-field-initializers -DGP4_NEON -I$(R)/core/include -I$(A)/src -I$(A) $(if $(SAN),-fsanitize=address$(comma)undefined -fno-sanitize-recover=undefined)
SRC := $(wildcard $(A)/src/*.cpp) $(addprefix $(R)/core/src/,gfx.cpp gfx_raster.cpp pack.cpp pose.cpp hud.cpp)
OBJ := $(addprefix $(O)/,$(notdir $(SRC:.cpp=.o)))
VPATH := $(A)/src:$(R)/core/src:$(A)/sim
all: $(O)/juego $(if $(wildcard $(A)/sim/pruebas.cpp),$(O)/pruebas)
$(O)/juego: $(O)/main.o $(OBJ)
	$(CXX) $(F) $^ -o $@ -lpthread
$(O)/pruebas: $(O)/pruebas.o $(OBJ)
	$(CXX) $(F) $^ -o $@ -lpthread
$(O)/pruebas.o: F += -fno-access-control -Wno-class-memaccess
$(O)/%.o: %.cpp
	@mkdir -p $(O)
	$(CXX) $(F) -MMD -c $< -o $@
-include $(wildcard $(O)/*.d)
