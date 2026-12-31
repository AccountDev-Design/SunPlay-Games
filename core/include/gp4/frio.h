#pragma once
// Tablas que se usan de tarde en tarde. En un modulo .spx van al segmento de la PSRAM; sin decir nada acabarian en la memoria interna, que en la placa
// es poca y tiene que salir de una sola pieza. Nada con operaciones atomicas: en la PSRAM no funcionan
#if defined(SUNPLAY) && defined(__riscv)
#define GP4_FRIO __attribute__((section(".frio")))
#else
#define GP4_FRIO
#endif
