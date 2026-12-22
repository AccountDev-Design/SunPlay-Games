# Simulador y pruebas del juego en el PC.   make -C tools/sim -j8 [SAN=1] [OUT=carpeta]
R := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../..)
comma := ,
OUT ?= $(R)/build/sim$(if $(SAN),_san)$(if $(TSAN),_tsan)
CXX ?= g++
F := -std=c++20 -O2 -g -march=native -Wall -Wextra -Wno-misleading-indentation -Wno-missing-field-initializers -Wno-sign-compare -Wno-volatile -I$(R) -I$(R)/core/include
F += $(if $(SAN),-fsanitize=address$(comma)undefined $(if $(RECOVER),,-fno-sanitize-recover=undefined)) $(if $(TSAN),-fsanitize=thread)
CORE := gfx gfx_raster pack hud pose props vehicles model buildings
SRC := $(CORE:%=core/src/%.cpp) $(patsubst $(R)/%,%,$(wildcard $(R)/game/*.cpp $(R)/game/*/*.cpp))
OBJ := $(SRC:%.cpp=$(OUT)/%.o)
BIN := $(patsubst $(R)/tools/sim/%.cpp,%,$(wildcard $(R)/tools/sim/*.cpp))
all: $(BIN:%=$(OUT)/%)
$(OUT)/%: $(OUT)/tools/sim/%.o $(OBJ)
	$(CXX) $(F) $^ -o $@ -lpthread
$(OUT)/%.o: $(R)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(F) -MMD -c $< -o $@
.PRECIOUS: $(OUT)/%.o
-include $(shell find $(OUT) -name '*.d' 2>/dev/null)
