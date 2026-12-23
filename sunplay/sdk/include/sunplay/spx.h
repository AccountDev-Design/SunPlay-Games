#ifndef SUNPLAY_SPX_H
#define SUNPLAY_SPX_H
/* Modulo ejecutable .spx: un ELF ya enlazado, reducido a lo que necesita el cargador.
 *
 *   cabecera | segmento 0 (codigo y constantes: PSRAM) | segmento 1 (codigo rapido y datos: interna) | reubicaciones
 *
 * Cada segmento se carga en cualquier direccion multiplo de 4096. Como el desplazamiento es
 * multiplo de 4096, los 12 bits bajos de cada direccion no cambian y basta con tres reglas (ver
 * spx_load): es lo que permite usar codigo normal, sin -fPIC y sin perder velocidad. */
#include <stdint.h>
#define SPX_MAGIC 0x31585053u  /* "SPX1" */
#define SPX_RV32IMAFC 1        /* rv32imafc, ilp32f: ESP32-P4 */
#define SPX_HOST 2             /* solo simulador */
#define SPX_PAGE 4096u
typedef struct {
  uint32_t link;               /* direccion con la que se enlazo */
  uint32_t file, mem;          /* bytes en el archivo y en memoria (el resto, a cero) */
  uint32_t offset;             /* en el archivo */
} SpxSegment;
typedef struct {
  uint32_t magic;
  uint16_t header, machine;
  uint16_t api_major, api_minor;  /* con la que se compilo */
  uint32_t entry;              /* direccion de enlace de _sp_start(const SpApi*) */
  uint32_t stack;              /* pila de la tarea principal */
  SpxSegment seg[2];
  uint32_t reloc, relocs;      /* posicion y numero */
  uint32_t total;              /* tamano del archivo */
  uint32_t crc;                /* CRC-32 de todo lo que sigue a la cabecera */
  uint32_t reserved;
} SpxHeader;
/* Reubicacion: 31 segmento que se corrige, 30..29 tipo, 28..27 segmento al que apunta, 26..0 posicion */
enum { SPX_ABS32, SPX_HI20, SPX_PCREL_HI20 };
enum { SPX_TO_SEG0, SPX_TO_SEG1, SPX_TO_FIXED };
#endif
