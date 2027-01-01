# SunPlay OS: arquitectura

## En una página

```
      Interfaz (LVGL)            Juego .spx
           │                         │  tabla SpApi
      System ── GameHost ────────────┘
           │
  Unidades · Biblioteca · Instalador · Partidas · Tienda · Connect
           │
          Hal ── placa (firmware/main)  o  PC (sim)
```

`os/` no conoce la placa: todo pasa por la clase `Hal` (`os/hal.h`). El mismo código corre en el PC, y
por eso se puede probar sin hardware.

| Tarea | Trabajo | Núcleo |
|---|---|---|
| `interfaz` | Pantalla, menús y mandos. Nunca espera a un disco ni a la red | 0 |
| `archivos` | Buscar juegos, catálogo, copias de partidas | 1 |
| `trabajos` | Instalar y descargar juegos: uno cada vez | 1 |
| `red` | La única que habla con el ESP32-C6 | 1 |
| Controladores | USB, táctil, sonido | 0 y 1 |
| Las del juego | Las que pida; se apuntan y se liberan al salir | 0 y 1 |

Las tareas avisan a la interfaz con una cola de eventos (`os/base/events.h`).

## Carpetas

| Carpeta | Contenido |
|---|---|
| `os/base` | Texto, JSON, tareas, registro, eventos |
| `os/storage` | Unidades y escritura segura |
| `os/package`, `os/games` | Formatos `.spg` y `.spx`, biblioteca, instalador y ejecución |
| `os/saves`, `os/net`, `os/input`, `os/system` | Partidas; red y tienda; mandos; ajustes, monitor y recuperación |
| `os/ui` | Interfaz |
| `sdk` | Lo que necesita un juego: `api.h`, arranque y compilación |
| `firmware` | Proyecto ESP-IDF |
| `sim`, `tests` | Consola en el PC y pruebas |
| `apps/gta-retro-p4` | Adaptación del juego y su manifiesto |
| `tools`, `bin` | Herramientas de PC y binarios listos |

## Paquete `.spg`

Un archivo con todo: cabecera, manifiesto JSON, índice con el SHA-256 de cada archivo, firma opcional
(ECDSA P-256) y datos en bloques de 64 KB comprimidos. Los detalles están en `os/package/spg.h`.

| Campo del manifiesto | Uso |
|---|---|
| `id`, `name`, `version`, `developer`, `description` | Identificación |
| `min_os`, `arch` | Se rechaza si no encaja |
| `previous` | Opcional. Identificadores que tuvo antes el juego: la primera vez que se abre, hereda una copia de sus partidas. Las originales no se tocan |
| `exec`, `icon`, `cover` | Módulo e imágenes |
| `requires` | `psram_kb`, `fast_kb`, `keyboard`, `mouse` |
| `video` | Tamaño de imagen y si admite la resolución del sistema |

Límites: 2 GB por paquete, y rutas de hasta 95 bytes sin `..` ni nombres reservados.

```
python sunplay/tools/spg.py crear CARPETA juego.spg [--clave privada.pem]
python sunplay/tools/spg.py ver juego.spg
```

Un paquete sin firma se instala con un aviso. Con una clave pública al compilar, los paquetes firmados
con ella salen como oficiales. La versión de `bin/` **no lleva clave**. Un `.spg` solo puede ser un
juego: cualquier otro tipo se rechaza.

## Crear un juego

Un juego es un módulo `.spx`: código que el sistema carga en cualquier dirección. Incluye
`sunplay/api.h`, escribe `int sp_main(const SpApi* api)` y compila con `sdk/compilar.sh`. La tabla da
memoria, tareas, archivos, imagen, sonido y mandos.

En cada imagen hay que atender `poll()`: pausa, guardar, salir y unidad desconectada. El ejemplo más
corto está en `tests/spx/modulo.cpp`; el real, en `apps/gta-retro-p4/puerto.cpp`.

**No hay aislamiento.** El P4 no protege una tarea de otra: un juego defectuoso puede tirar la consola.
Al volver, el sistema dice qué juego fue. Instala solo juegos de confianza.

## Instalar y guardar

1. Se comprueban el paquete, la compatibilidad y el espacio. El usuario **siempre** elige el destino.
2. Se copia en `SunPlay/juegos/<id>.new` y se vuelve a leer para verificar.
3. Un cambio de nombre lo activa. La versión anterior se conserva hasta ese momento.

Un corte de corriente en cualquier paso deja la versión vieja o la nueva, nunca media. Se ha probado
cortando en 45 puntos distintos.

| Ruta en la unidad | Contenido |
|---|---|
| `SunPlay/juegos/<id>/` | Juego instalado |
| `SunPlay/partidas/p<perfil>/<id>/` | Partidas. No se borran al actualizar ni al desinstalar |
| `SunPlay/respaldo/…` | Última copia comprobada |
| `SunPlay/descargas/` | Descargas a medias, que se reanudan |

Unidades: FAT32 (también FAT12 y FAT16) con tabla MBR. El sistema solo formatea su memoria interna: la
primera vez, o si lo pides en *Configuración*.

## Tienda

Lee un `catalogo.json` de un servidor HTTPS. **No hay ninguno configurado**: la tienda lo dice y no
finge descargas. Para publicar, `tools/catalogo.py CARPETA` crea el catálogo; la dirección se pone en
*Configuración → Red*.

## Actualizar el firmware

SunPlay OS 1.0 **no se actualiza solo**: ni por Wi-Fi, ni desde la tienda, ni desde una memoria USB. El
firmware de la consola y el del ESP32-C6 se graban desde un PC ([cómo](SUNPLAY_PLACA.md#actualizar-desde-el-pc)).
La tienda descarga juegos y nada más.

Hay una sola copia del sistema, de 5 MB. Si la grabación se corta, se vuelve a grabar desde el PC.

## Recuperación

- Tres arranques fallidos seguidos abren el **modo de recuperación**, sin red ni juegos.
- No se activan Secure Boot ni cifrado de Flash: son irreversibles y no se han autorizado.

## Dependencias

| Pieza | Versión | Licencia |
|---|---|---|
| ESP-IDF | 5.5.5 | Apache-2.0 |
| LVGL | 9.3.0, con una corrección | MIT |
| ESP-Hosted | 2.13.1, con tres correcciones | Apache-2.0 |
| esp_wifi_remote | commit `896c12e` | Apache-2.0 |
| protobuf-c | 1.4.1 | BSD-2 |
| Figtree | Tipografía | OFL 1.1 |

`tools/dependencias.py` las descarga, aplica las correcciones y comprueba el resultado.

## Límites conocidos

- Nada se ha probado en la placa, ni la velocidad, ni el Wi-Fi, ni la ejecución de módulos desde PSRAM.
- GTA Retro P4 ocupa 78 MB: no cabe en la memoria interna (5,6 MB).
- Sin exFAT, NTFS ni GPT.
- La contraseña del Wi-Fi se guarda sin cifrar.
- Una MicroSD puesta con la consola encendida no aparece hasta pulsar *Buscar*.
- Con un concentrador, las unidades van a 1 MB/s como mucho.
- La placa no puede cortarse la corriente: *Apagar* deja pantalla y sonido apagados.
- Bluetooth no está incluido.
