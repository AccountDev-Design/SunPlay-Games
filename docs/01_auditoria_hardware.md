# 01 · Auditoría de hardware

Estados usados en todos los documentos:

- **Hardware**: probado en la placa real.
- **Simulación**: probado en PC o en QEMU con el compilador del P4.
- **Compilado**: compila, sin probar.
- **Documentado**: lo dice el fabricante o Espressif; no lo hemos comprobado.
- **Pendiente**: sin verificar.

## Placa GUITION JC4880P443C_I_W

| Elemento | Dato | Estado | Fuente |
|---|---|---|---|
| CPU | ESP32-P4, dos núcleos RISC-V con coma flotante, 360 MHz | Documentado | [1], [2] |
| Revisión del chip | 1.x (menor que 3) | Pendiente: la pantalla de resultados la muestra | Deducción: el entorno actual del propietario (arduino-esp32 3.2.0) genera binarios para 0.x–1.x y funcionan |
| SRAM interna | 768 KB; 256 KB se dedican a caché L2 | Documentado | ESP-IDF 5.5.5 |
| PSRAM | 32 MB, 200 MHz | Documentado; velocidad pendiente | [1] |
| Flash | 16 MB | Documentado | [1] |
| Pantalla | IPS 4,3", 480×800 vertical, controlador ST7701, MIPI-DSI de 2 líneas | Hardware, con FlexOS | FlexOS |
| Táctil | GT911, I²C en GPIO 7 y 8, reset en GPIO 3 | Hardware, con FlexOS | FlexOS |
| Luz de fondo | GPIO 23, PWM de 20 kHz | Hardware, con FlexOS | FlexOS |
| Reset de pantalla | GPIO 5 | Hardware, con FlexOS | FlexOS |
| Escalado y giro 2D | PPA y DMA2D del chip | Compilado | ESP-IDF |
| Audio | Códec ES8311 y amplificador NS4150 | Compilado | Planos de la placa |
| Radio | ESP32-C6 aparte (Wi-Fi 6 a 2,4 GHz y Bluetooth) | Documentado | [2] |
| USB | Dos conectores USB-C, uno rápido y otro lento | Compilado | Planos de la placa, ESP-IDF |

"FlexOS" es el sistema del propietario del proyecto, que ya funciona en esta
placa. De él salen los pines, los tiempos del panel y la tabla de arranque del
ST7701 que usa `firmware/components/placa/board.cpp`.

[1]: https://manuals.plus/ae/1005009618259341
[2]: https://www.cnx-software.com/2025/08/12/4-3-inch-touch-display-board-features-single-esp32-p4-esp32-c6-module-supports-camera-and-speakers/

Otras configuraciones consultadas:
[Home Assistant](https://community.home-assistant.io/t/guition-esp32-p4-jc4880p443-working-config/999211) y
[EspControl](https://jtenniswood.github.io/espcontrol/screens/jc4880p443).

## Lo que condiciona el diseño

**No hay GPU 3D.** El PPA solo escala, gira y mezcla rectángulos. Todos los
triángulos los dibuja la CPU, por eso la imagen interna es de 320×180.

**La memoria rápida es poca.** De 512 KB internos utilizables, el código crítico y
el sistema ocupan unos 110 KB y la imagen de trabajo con su profundidad, 225 KB.
Lo que sobra tiene que alcanzar para USB y audio.

**De 320×180 a la pantalla.** 320×180 × 2,5 = 800×450: escala exacta y sin
deformar. El panel es de 480 de alto en horizontal, así que quedan dos franjas
negras de 15 píxeles.

**Refresco.** Con los tiempos de FlexOS el panel va a unos 60 Hz, así que 30 FPS
son exactamente dos refrescos por imagen.

## USB: teclado y almacenamiento a la vez

Antecedente: DOOM reaccionó a pulsaciones de un Logitech K400+ por su receptor.
Eso prueba que algún conector funciona como host. **No** prueba que DOOM quede
validado ni que un disco y un teclado funcionen juntos.

ESP-IDF 5.5 documenta un límite que afecta de lleno al plan. Su controlador de
concentradores no tiene *Transaction Translator*: con un hub en el controlador
rápido **no se admiten dispositivos Full Speed o Low Speed**, que es lo habitual en
teclados y receptores inalámbricos
([documentación de USB Host](https://docs.espressif.com/projects/esp-idf/en/v6.0/esp32p4/api-reference/peripherals/usb_host.html)).

Los planos de la placa muestran **dos conectores USB-C con controladores
distintos**, así que cabe la opción A (documentado; sin probar):

| Conector | Controlador | Uso en el juego |
|---|---|---|
| Rápido (480 Mbit/s) | USB OTG de alta velocidad | Memoria USB |
| Lento (12 Mbit/s), GPIO 24 y 25; es el que el PC ve como COM | Consola, o segundo controlador host | Teclado y ratón, si al encender no hay un PC |

| Modo | Cómo | Inconveniente |
|---|---|---|
| Directo (por defecto) | Memoria en el rápido y teclado en el lento | Los dos conectores ocupados: la corriente entra por un cable OTG en Y o por la batería |
| Hub | Todo en un concentrador en el conector rápido, a 12 Mbit/s | La memoria baja a 1 MB/s como mucho |

Se cambia en el launcher, *Prueba de la placa → Modo*. **No se promete el uso
simultáneo hasta probarlo**: ver la [guía de pruebas](grabar_en_la_placa.md).

## Sonido

Según los planos: códec ES8311 en el bus del táctil (dirección 0x18), reloj en GPIO
13, 12 y 10, datos en GPIO 9 y amplificador en GPIO 11. Estado: compilado, sin probar.
