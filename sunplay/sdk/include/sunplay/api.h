#ifndef SUNPLAY_API_H
#define SUNPLAY_API_H
/* SunPlay OS: interfaz entre el sistema y los juegos (ABI de C, estable).
 *
 * El juego es un modulo .spx que el sistema carga en memoria. No se enlaza con el sistema: recibe
 * un puntero a esta tabla y todo pasa por ella. Reglas de la ABI:
 *   - solo enteros, punteros y estructuras por puntero (nada de coma flotante en los parametros);
 *   - las funciones nuevas se anaden AL FINAL y suben SP_API_MINOR: comprueba api->size antes de
 *     usar una que no estuviera en la 1.0;
 *   - un cambio incompatible sube SP_API_MAJOR y el sistema rechaza el modulo antiguo.
 *
 * No hay procesos aislados: el ESP32-P4 no tiene MMU por tarea. Un juego que escribe fuera de su
 * memoria puede tirar la consola. Lo que si hace el sistema es apuntar cada tarea, bloque de
 * memoria, archivo y semaforo que pide el juego y liberarlo al salir. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SP_API_MAJOR 1
#define SP_API_MINOR 0

enum { SP_LOG_ERROR, SP_LOG_WARN, SP_LOG_INFO };

/* Memoria. FAST es la interna: poca, y la unica donde funcionan las operaciones atomicas
 * compuestas (fetch_add, exchange...) en el P4. BIG es la PSRAM. Todo llega a cero. */
enum { SP_MEM_BIG, SP_MEM_FAST };

/* Carpetas del juego. APP: donde esta instalado, solo lectura. SAVE: partidas del perfil activo;
 * no se borra al actualizar ni al desinstalar. */
enum { SP_DIR_APP, SP_DIR_SAVE };

/* Prioridades de tarea, de menor a mayor. */
enum { SP_PRIO_IO, SP_PRIO_GAME, SP_PRIO_AUDIO };

typedef struct {
  uint32_t fast_free, fast_min, big_free, big_min;
} SpMemInfo;

typedef struct {
  uint16_t w, h;     /* imagen RGB565 que entregara el juego; el sistema la amplia a la pantalla */
  uint8_t pace;      /* refrescos minimos por imagen: 1 = 60 Hz, 2 = 30 Hz */
  uint8_t reserved[3];
} SpVideoMode;

enum { SP_IN_KEY = 1, SP_IN_BUTTON, SP_IN_MOVE, SP_IN_WHEEL, SP_IN_TOUCH, SP_IN_DEVICES };
typedef struct {
  uint8_t type;
  uint8_t code;      /* KEY: codigo USB HID (0xE0..0xE7 modificadores). BUTTON: 0 izq, 1 der, 2 centro... */
  uint8_t down;      /* KEY, BUTTON, TOUCH. DEVICES: bit 0 hay teclado, bit 1 hay raton */
  uint8_t reserved;
  int16_t x, y;      /* MOVE: desplazamiento. WHEEL: y. TOUCH: posicion en pixeles de la imagen del juego */
} SpInput;

/* Peticiones del sistema al juego. Se recogen con poll(), una vez por imagen, y se contestan con
 * ack(). Mientras el menu rapido esta abierto, present() no vuelve: el juego queda parado en esa
 * llamada y su reloj micros() tambien. */
enum {
  SP_EV_NONE,
  SP_EV_PAUSE,        /* se va a abrir el menu rapido: calla el sonido y suelta las teclas */
  SP_EV_RESUME,
  SP_EV_SAVE,         /* guarda la partida y contesta ack(SP_EV_SAVE, SP_OK o un error) */
  SP_EV_QUIT,         /* termina: para tus tareas y vuelve de sp_main() */
  SP_EV_STORAGE_LOST, /* se fue la unidad donde esta instalado (arg = SP_DIR_APP) o la de partidas */
  SP_EV_STORAGE_BACK  /* ha vuelto la misma unidad, ya comprobada. Los archivos abiertos no sirven */
};
typedef struct {
  int32_t type, arg;
} SpEvent;

enum { SP_OK = 0, SP_ERR = -1, SP_ERR_NODRIVE = -2, SP_ERR_FULL = -3, SP_ERR_BUSY = -4, SP_ERR_NOTHING = -5 };

typedef struct {
  const char* os_version;
  const char* game_id;
  const char* game_version;
  const char* profile;       /* nombre del perfil activo */
  const char* language;      /* "es" */
  uint16_t display_w, display_h;
  uint8_t resolution_sync;   /* 1: el usuario pide que los juegos compatibles usen display_w x display_h */
  uint8_t reserved[3];
} SpSystem;

typedef struct SpApi {
  uint32_t size;             /* sizeof(SpApi) del sistema */
  uint16_t major, minor;
  const SpSystem* sys;

  /* Registro y reloj. micros() no avanza mientras el sistema tiene parado el juego. */
  void (*log)(int32_t level, const char* text);
  uint64_t (*micros)(void);
  void (*sleep_ms)(uint32_t ms);

  /* Memoria */
  void* (*alloc)(uint32_t size, uint32_t align, int32_t kind);
  void* (*resize)(void* p, uint32_t size);          /* solo SP_MEM_BIG */
  void (*release)(void* p);
  void* (*arena)(uint32_t* size);                   /* bloque interno unico (230 400 bytes) para el dibujo; ya a cero */
  void (*mem_info)(SpMemInfo* out);

  /* Tareas y sincronizacion. core: 0, 1 o -1. big_stack: pila en PSRAM (mas lenta). La funcion de
   * la tarea debe volver cuando el juego termina. */
  void* (*task_start)(void (*fn)(void*), void* arg, const char* name, uint32_t stack, int32_t prio, int32_t core, bool big_stack);
  void* (*sem_new)(uint32_t max, uint32_t initial);
  bool (*sem_take)(void* sem, uint32_t ms);         /* UINT32_MAX: sin limite */
  void (*sem_give)(void* sem);
  void (*sem_free)(void* sem);
  void** (*task_local)(void);                       /* un puntero propio de cada tarea; lo usa el arranque del SDK */

  /* Archivos. Rutas relativas a la carpeta, con '/'. Cualquier llamada puede fallar si se tira del cable. */
  bool (*dir_ready)(int32_t dir);
  int32_t (*file_open)(int32_t dir, const char* path, bool write);  /* asa, o SP_ERR_* */
  int32_t (*file_read)(int32_t h, uint32_t ofs, void* p, uint32_t n);
  bool (*file_write)(int32_t h, const void* p, uint32_t n);         /* al final del archivo */
  bool (*file_close)(int32_t h);                                    /* false: no se pudo asegurar en disco */
  int64_t (*file_size)(int32_t dir, const char* path);              /* -1 si no existe */
  bool (*file_rename)(int32_t dir, const char* from, const char* to);
  bool (*file_remove)(int32_t dir, const char* path);
  bool (*make_dir)(int32_t dir, const char* path);
  int32_t (*list)(int32_t dir, const char* path, char (*names)[64], int32_t max);
  bool (*space)(int32_t dir, uint64_t* total, uint64_t* free);

  /* Ajustes pequenos del juego (hasta 4 KB), por perfil, con escritura segura. */
  int32_t (*config_load)(const char* key, void* p, uint32_t n);     /* bytes leidos o SP_ERR_* */
  bool (*config_save)(const char* key, const void* p, uint32_t n);

  /* Imagen */
  int32_t (*video_mode)(const SpVideoMode* mode);
  void (*present)(const uint16_t* image);           /* no toques la imagen hasta que video_wait() vuelva */
  void (*video_wait)(void);

  /* Sonido: estereo de 16 bits intercalado. audio_write espera a que haya sitio. */
  int32_t (*audio_open)(uint32_t rate);
  bool (*audio_write)(const int16_t* stereo, uint32_t frames);

  /* Mandos y peticiones del sistema */
  int32_t (*input)(SpInput* out, int32_t max);
  bool (*poll)(SpEvent* out);
  void (*ack)(int32_t event, int32_t result);
} SpApi;

/* Lo que escribe el juego. Devuelve 0 si termino bien; otro valor se ensena como error. */
int sp_main(const SpApi* api);
#ifdef __cplusplus
}
#endif
#endif
