#pragma once
// Inventario de la memoria interna: quien ha pedido lo que queda sin devolver, cuanto le sobra a
// cada pila y como estan los monticulos. Lo pide el PC con la orden "memoria".
#include <cstddef>
namespace memoria {
void begin();                    // desde aqui se apunta cada reserva interna
void inspect(char* out, size_t n);
}  // namespace memoria
