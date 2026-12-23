# Placa del producto: GUITION JC4880P443C_I_W_Y

Es la referencia para los controladores de SunPlay OS. El sufijo `_Y` es la misma placa
`JC4880P443C_I_W` **con carcasa** [G1]; las fichas de Guition dan las mismas características
para las dos. No se ha encontrado una comparación de sus esquemas.

## De dónde sale cada dato

| Marca | Significado |
|---|---|
| **Medido** | Probado en la placa real; hay registro en este repositorio |
| **Esquema** | Leído en las hojas del esquema de Guition [E] |
| **IDF** | Comprobado en el código de ESP-IDF 5.5.5, la versión del proyecto |
| **Comunidad** | Lo publica quien tiene la placa [C1][C2]; no comprobado aquí |
| **Pendiente** | Nadie lo ha comprobado para este proyecto |

## Resumen

| Elemento | Dato | Marca |
|---|---|---|
| Procesador | ESP32-P4, 2 núcleos RISC-V a 360 MHz, revisión 1.0 | Medido |
| PSRAM | 32 MB a 200 MHz | Medido (velocidad) |
| RAM interna | 768 KB, de los que 256 KB son caché L2 | IDF |
| Flash | 16 MB NOR | Ficha de Guition; el firmware de 16 MB arranca en la placa |
| Conectividad | ESP32-C6 aparte, por SDIO | Esquema, Comunidad |
| Pantalla | IPS 4,3", **480 × 800 en vertical**, ST7701S, MIPI-DSI de 2 líneas | Medido |
| Táctil | GT911 capacitivo | Medido, con FlexOS |
| Sonido | ES8311, amplificador NS4150, conector de altavoz de 2 patillas | Esquema |
| Tarjeta | Ranura TF, SDMMC de 4 bits | Esquema |
| Energía | 5 V; cargador y elevador de batería IP5306 | Esquema |

## Patillas

| Función | GPIO | Marca |
|---|---|---|
| Pantalla: reset / luz (PWM a 20 kHz) | 5 / 23 | Medido, con FlexOS |
| Pantalla: alimentación MIPI | LDO interno 3, 2,5 V | Medido |
| I²C compartido por táctil (0x5D o 0x14) y códec (0x18) | SDA 7, SCL 8 | Medido, con FlexOS |
| Táctil: reset | 3 (otras fuentes dicen 22 [C3]) | Medido con el 3 |
| Sonido I²S: MCLK, BCLK, LRCK, datos al códec | 13, 12, 10, 9 | Esquema y Comunidad |
| Sonido: datos del micrófono / encendido del amplificador | 48 / 11 | Comunidad |
| TF: CLK, CMD, D0, D1, D2, D3 | 43, 44, 39, 40, 41, 42 | Comunidad; son las fijas de la ranura 0 en IDF |
| TF: alimentación | **LDO interno 4, 3,3 V** | Esquema (`ESP_LDO_VO4`) |
| TF: aviso de tarjeta puesta | **No existe** | Esquema |
| C6 por SDIO: CLK, CMD, D0-D3 | 18, 19, 14, 15, 16, 17 | Comunidad, tres fuentes |
| C6: reset | 54 | Comunidad |
| Batería: tensión, con divisor 68 k / 100 k | 53 (ADC2, canal 4) | Esquema, IDF |
| Botón BOOT | 35 | Comunidad |

GPIO 45 aparece en el esquema como control de la tarjeta, pero su resistencia no está montada.

## Pantalla: de 480 × 800 a 800 × 480

El panel se refresca en vertical y el ST7701S no gira la imagen por hardware en modo vídeo, así
que **cambiar la resolución en una constante no sirve**. Solución:

1. La interfaz se dibuja en un lienzo horizontal de 800 × 480 RGB565 (768 KB, en PSRAM).
2. El PPA del P4 lo gira 270° sin gastar CPU y lo escribe en el framebuffer oculto de 480 × 800.
3. El cambio de framebuffer se hace en el refresco: no se ve a medio dibujar.

| Dato | Valor | Marca |
|---|---|---|
| Giro + ampliación ×2,5 de una imagen del juego | 5,75 ms, 3085 refrescos sin errores | Medido |
| Giro de 800 × 480 sin ampliar | Unos 6 a 8 ms, calculado a partir del anterior; el refresco dura 16,7 ms | Pendiente |
| Escritura de la CPU en PSRAM | 151 MB/s | Medido |
| Tiempos del panel | 34 MHz; horizontal 12/42/42, vertical 2/8/166; unos 60 Hz | Medido |

Solo hay dos framebuffers del panel y un lienzo: 2,3 MB en total. Copiar un lienzo entero con la
CPU costaría 5 ms, así que la interfaz redibuja solo lo que cambia.

## USB

Los dos conectores USB-C van a controladores distintos del P4.

| Conector | Controlador | Uso |
|---|---|---|
| *High Speed* | OTG de 480 Mbit/s | **Host**: memorias, discos, concentrador |
| *Full Speed* (GPIO 24 y 25) | USB Serial/JTAG, o el segundo OTG, a 12 Mbit/s | Consola del PC, **o host** para teclado y ratón. Se decide al encender |

Es USB 2.0: no hay velocidades 3.x, aunque el disco lo sea.

**Concentradores.** El controlador de Espressif no traduce velocidades (*Transaction
Translator*): con el concentrador a 480 Mbit/s no ve teclados ni ratones. Se resuelve trabajando
a 12 Mbit/s, el modo hub. Medido en esta placa: memoria, receptor Logitech y ratón detectados a
la vez; la memoria baja a 1,07 MB/s ([09](09_usb_hub.md)). La alternativa rápida es un conector
para cada cosa.

| Aparato | Estado |
|---|---|
| Memoria USB, FAT32 | Medido, en los dos modos |
| Receptor Logitech y ratón, detectados tras un concentrador | Medido |
| Que sus teclas y movimientos lleguen al sistema | Simulado; pendiente en placa |
| Lector de MicroSD USB, SSD, HDD | Pendiente. Usan el mismo protocolo que una memoria (BOT); un disco que solo hable UAS no funcionará |

## Alimentación: la limitación más importante

Del esquema:

- **Los dos USB-C comparten la misma línea de 5 V (`USB5V_IN`), y es una entrada.** Los dos se
  anuncian como consumidores (5,1 kΩ a masa en CC). No hay interruptor, límite de corriente ni
  aviso de sobrecarga.
- Un aparato USB solo recibe corriente si **otra fuente** mete 5 V: un cargador en el otro USB-C,
  el conector de 4 patillas `CN2`, o un concentrador con alimentación propia.
- **La batería no alimenta los USB**: el IP5306 da corriente a la placa, no a `USB5V_IN`.

Consecuencias para SunPlay OS:

| Regla | Motivo |
|---|---|
| No se ofrece "apagar la unidad": solo desmontarla | No hay interruptor de los 5 V |
| Al detectar un HDD o SSD se avisa de que use un concentrador alimentado | Un HDD de 2,5" puede pedir picos de cerca de 1 A y un USB 2.0 solo garantiza 0,5 A. La placa no puede medirlo |
| No hay apagado por programa: *Apagar* cierra todo, apaga la pantalla y duerme | El botón de encendido va al IP5306, no al P4 |
| La batería solo se enseña si el usuario indica que la tiene | Se puede medir su tensión, pero no saber si está puesta |

El consumo total no está medido.

## Conectividad (ESP32-C6)

El P4 no tiene radio. Wi-Fi y Bluetooth LE los da el C6 con **ESP-Hosted** por SDIO; el P4 usa la
interfaz normal de Wi-Fi de ESP-IDF a través de `esp_wifi_remote`.

- La placa sale de fábrica con el firmware **2.3.0** en el C6. Con un sistema más nuevo en el P4,
  la conexión se cae en bucle hasta actualizarlo a 2.12 o posterior; allí se hizo por el puerto
  serie del conector `JP1` [C1]. SunPlay OS enseña la versión del C6 y puede actualizarlo por SDIO.
- TF y C6 usan las dos ranuras del **mismo** controlador SDMMC: iniciarlo o cerrarlo desde los dos
  sitios a la vez acaba en PANIC. Detalles y solución en [CONECTIVIDAD_C6.md](CONECTIVIDAD_C6.md).
- Bluetooth LE: SunPlay OS 1.0 no lo necesita (los mandos son USB) y no se activa.

## Memoria y Flash

| Dato | Valor | Marca |
|---|---|---|
| Interna libre con el juego en marcha | Mínimo de 772 a 2648 bytes | Medido |
| Tampón de dibujo del juego | 230 400 bytes en un solo bloque interno | Medido: solo cabe reservado al enlazar |
| Operaciones atómicas compuestas en PSRAM | No funcionan; sus variables van en la interna | [Registro](registro.md) del juego |
| Ejecutar código desde PSRAM | Permitido en la revisión 1.x si se desactiva `ESP_SYSTEM_PMP_IDRAM_SPLIT`; a cambio se pierde la protección contra ejecutar datos | IDF; pendiente en placa |

**La memoria interna es el recurso crítico.** Por eso el Wi-Fi se apaga al empezar un juego y la
memoria de la interfaz va a la PSRAM.

Reparto de los 16 MB de Flash para SunPlay OS:

| Partición | Tamaño | Para |
|---|---|---|
| `nvs`, `otadata`, `phy_init` | 72 KB | Ajustes y firmware activo |
| `ota_0`, `ota_1` | 5 MB cada una | Dos copias del sistema: actualizar sin pisar la activa |
| `coredump` | 256 KB | Motivo del último fallo |
| `interno` | El resto, unos 5,6 MB | Almacenamiento interno: partidas y juegos pequeños |

**GTA Retro P4 ocupa unos 78 MB y no cabe en el almacenamiento interno.** El instalador lo
ofrece, calcula el espacio y explica que no cabe. El juego va en USB, TF, SSD o HDD.

Sistemas de archivos: **FAT12, FAT16 y FAT32 con tabla MBR**. La FATFS de ESP-IDF 5.5 trae exFAT y
GPT desactivados; NTFS y ext4 no existen para esta placa. Límite por archivo en SunPlay OS: 2 GB.

## Dependencias

| Pieza | Versión |
|---|---|
| ESP-IDF, con su FreeRTOS para dos núcleos | 5.5.5; revisión mínima del chip, 1.0. **No sirve para chips de revisión 3** |
| Pila USB, HID y discos | Copia corregida de Espressif, en `firmware/components/` |
| LVGL | 9.3.0 |
| ESP-Hosted, para el C6 | 2.13.1 |

## Llevarlo a otra placa

Solo conocen esta placa `firmware/components/placa/` (pantalla, táctil, sonido) y la capa de
hardware de SunPlay OS. El resto trabaja con una interfaz abstracta, la misma que usa el simulador.

## Sin comprobar

- El paquete oficial de Guition (`JC4880P443C_I_W.zip`) y la ficha en manuals.plus: esta sesión
  no tiene acceso a esos servidores. Lo atribuido a la ficha viene del resumen de un buscador.
- Tarjeta TF, altavoz, Wi-Fi, SSD, HDD, batería y consumo, en tu placa.

## Fuentes

- [E] Hojas del esquema de Guition publicadas en
  [ultramcu/guition-jc4880p443c-i-w](https://github.com/ultramcu/guition-jc4880p443c-i-w): 01 (códec y
  tarjeta), 02 (altavoz y energía) y 03 (USB, luz y batería).
- [G1] [Especificación JC4880P443C_I_W/Y](https://manuals.plus/m/50306097eab8b1c4f709803508d5ad19d1f8c0c50ee8087b09e3af2731c94ca3)
  y [catálogo de Guition](https://www.guition.com/esp32p4-display-module/esp32p4-screen-module).
- [C1] El mismo repositorio: notas de Wi-Fi, tarjeta y patillas.
- [C2] [homeassistant_espscreen](https://github.com/MaxGramser/homeassistant_espscreen/blob/main/docs/JC4880P443.md).
- [C3] [Guition-JC/Guition, incidencia 16](https://github.com/Guition-JC/Guition/issues/16).
- Medidas propias: [fase2_placa_real.csv](data/fase2_placa_real.csv) y [USB con concentrador](09_usb_hub.md).
