# Conectividad ESP32-C6: auditoría e integración desde Flex OS

Referencia: `Flex-OS-Ecosistema`, rama `claude/flexos-ota-system-blq9g9-2csacx`, commit `5dbc949`
(solo lectura). Flex OS es un *sketch* de Arduino (`arduino-esp32` 3.2.1, ESP-IDF 5.4); SunPlay OS usa
ESP-IDF 5.5.5. Debajo es la misma pila: **ESP-Hosted** por SDIO y `esp_wifi_remote`.

## Qué enseña Flex OS

Lo valioso no es código portable, sino lo aprendido en esta misma placa. Cada regla está escrita en
su código o en sus documentos.

| Regla de Flex OS | Por qué | Dónde |
|---|---|---|
| Arrancar no toca la radio | Si el enlace fallaba, fallaba en cada arranque: bucle de PANIC | `FlexOS_Ultra_Network.h` |
| Ninguna llamada de Wi-Fi desde el hilo de la interfaz | Hasta `WiFi.status()` cruza el SDIO y puede bloquear más que el *watchdog* | Igual, "regla de oro" |
| Reconexión automática solo tras una conexión manual correcta | Demuestra que patillas, versión y C6 funcionan | Igual |
| Marca en NVS antes del intento automático; si hay reinicio, no se repite | Fusible contra bucles | Igual |
| Exigir 48 KB de memoria interna libre antes de encender | Sin ella el fallo ocurre dentro del controlador | Igual |
| Guardar la contraseña solo si ha funcionado | Una mala se reintentaría en cada arranque | Igual |
| Ahorro de energía del Wi-Fi desactivado | Conexiones que parecen vivas y no contestan | `DIAGNOSTICO-ENLACE.md` |
| Nada de reservar memoria dentro de una sección crítica | Bloqueo o *watchdog* de interrupciones | `wifiScanTask` |
| Pilas de 8 KB para Wi-Fi y de 10 a 16 KB para HTTPS | Medidas en la placa | `FlexOS_Cloud.cpp` |
| **No sondear la MicroSD por temporizador** | Reintentar el montaje daba PANIC reproducibles | `MICROSD-MULTIMEDIA.md` |
| Montar la MicroSD antes de la red | Comparten controlador SDMMC | Igual |
| *Watchdog* a prueba de bajas | Levantar la pila podía dar de baja a la tarea | `FlexOS_Ultra_Power.h` |

**Bluetooth LE:** en Flex OS no llegó a funcionar en el P4. El código está desactivado (`#if 0`) y su
documentación explica lo que falta. No hay nada probado que reutilizar.

## Defectos encontrados en SunPlay OS

Los tenía la primera versión, que solo se había compilado.

| # | Defecto | Consecuencia probable en la placa | Estado |
|---|---|---|---|
| 1 | ESP-Hosted, de fábrica, **reinicia el P4** ante un fallo del enlace (`ESP_HOSTED_TRANSPORT_RESTART_ON_FAILURE=y`) | Reinicios con el C6 inestable. Es compatible con los que vio Flex OS, que usaba la misma biblioteca | Corregido |
| 2 | La interfaz pedía la señal al C6 cada segundo | Tirones y *watchdog* | Corregido |
| 3 | La interfaz apagaba la radio al abrir un juego y al apagar | Igual; `connect` puede tardar 20 s | Corregido |
| 4 | Conexión automática en cada arranque, sin fusible | Bucle de reinicios | Corregido |
| 5 | MicroSD sondeada cada 3 s, y su estado cada 0,7 s | El PANIC que Flex OS ya había sufrido | Corregido |
| 6 | Reconexión dentro del aviso de eventos, con pila de 2,3 KB | Desbordamiento o bloqueo | Corregido |
| 7 | Sin tratar el reinicio del C6 ni la caída del enlace | "Conectado" sin estarlo | Corregido |
| 8 | Contraseña guardada antes de probarla | Reintentos inútiles | Corregido |
| 9 | Pila de 8 KB para HTTPS | Desbordamiento | Corregido: 16 KB, en PSRAM |
| 10 | Montar la MicroSD y encender el C6 no estaban coordinados | PANIC (ver debajo) | Corregido: cerrojo común |
| 11 | Al soltar ESP-Hosted, `esp_wifi_remote` conservaba punteros a canales ya liberados | Escritura en memoria liberada al enviar un paquete. Ocurría en cada partida | Corregido |
| 12 | `esp_hosted_connect_to_slave()` siempre dice que ha ido bien | "Wi-Fi encendido" con el C6 ausente | Corregido: vale el aviso del enlace |
| 13 | Tras un primer fallo, ESP-Hosted agotaba sus reintentos hasta reiniciar | No se podía volver a conectar | Corregido en la biblioteca |
| 14 | Diez `ESP_ERROR_CHECK` al iniciar la tarjeta SDIO | Un C6 que contesta a medias tumba la consola | Corregido en la biblioteca |
| 15 | Unos 130 KB de colas y 24 KB de pilas en memoria interna (cálculo) | Sin sitio para el sistema ni el juego | Corregido: van a la PSRAM |

### La causa de los PANIC con la MicroSD

Flex OS dejó de sondear la tarjeta y los PANIC desaparecieron, sin llegar a explicarlos. Leyendo
ESP-IDF 5.5.5 y ESP-Hosted 2.13.1 aparece un mecanismo que los produce:

1. La MicroSD (ranura 0) y el C6 (ranura 1) comparten **un** controlador SDMMC.
2. Montar sin tarjeta inicia el controlador, falla y lo cierra si no hay más ranuras en uso.
3. Si ESP-Hosted está arrancando entre medias, su `sdmmc_host_init()` ve el controlador iniciado y
   sigue; al configurar su ranura ya está cerrado, recibe un error y termina en `assert(sdio_handle)`.

Es un análisis del código: **no se ha reproducido en la placa**. SunPlay OS lo evita de dos formas: no
sondea, y un cerrojo impide iniciar o cerrar el controlador desde dos sitios a la vez.

## Qué se reutiliza, qué se adapta y qué se reescribe

| Pieza | Decisión | Motivo |
|---|---|---|
| Patillas SDIO y reset, 4 bits, ranura 1 | Reutilizado | Idénticas |
| Fusible, conexión validada, memoria mínima, plazos de 15 s, sin ahorro de energía | Adaptado a `os/net/connect.*` | La lógica vale; el código dependía de `WiFi.*` y `Preferences` |
| Búsqueda de redes: sin duplicados ni nombres vacíos | Adaptado | Igual |
| Descarga de juegos con `Range` y comprobación | Ya existía en SunPlay OS con las mismas garantías | — |
| OTA | No se integra | SunPlay OS 1.0 se actualiza solo desde un PC |
| Tareas sueltas de Wi-Fi (buscar, conectar, apagar) | Reescrito: una sola tarea | Tres tareas que tocan la misma radio necesitan un orden |
| Eventos del enlace, reinicio del C6, recuperación | Escrito nuevo | Flex OS no los trataba |
| Bluetooth LE | No se integra | No hay nada probado y SunPlay OS 1.0 no lo necesita |

## Cómo funciona ahora

```
Interfaz ──pedido──▶ cola ──▶ tarea "red" ──▶ esp_wifi_remote ──▶ ESP-Hosted ──SDIO──▶ ESP32-C6
   ▲                            │    ▲                                                    │
   └── copia del estado ◀───────┘    └── cola de avisos ◀── eventos (IP, corte, reinicio) ◀┘
```

- `os/net/connect.*` decide; no depende de la placa y se prueba en el PC con un C6 simulado.
- `firmware/main/wifi.cpp` ejecuta. Los avisos solo dejan una nota en una cola de 16.
- **Arranque:** el C6 no se toca. Si una conexión hecha a mano funcionó alguna vez, se reconecta
  cuando el sistema lleva un rato estable, con el fusible puesto. En el modo de recuperación, nunca.
- **Corte del router:** reintenta con espera creciente, hasta un minuto entre intentos.
- **Clave incorrecta:** dos intentos. **Red que nunca ha funcionado:** cuatro.
- **C6 reiniciado, enlace perdido o tres consultas sin respuesta:** se para el C6, se suelta el enlace
  y se rehace. A la tercera caída en dos minutos se rinde y lo dice.
- **Jugar:** la radio se apaga y no se vuelve a llamar al C6 hasta cerrar el juego. Si al juego le
  falta memoria interna, la consola se reinicia y lo abre sola.
- **MicroSD:** se busca al encender y al pulsar *Buscar*. Si se saca, se detecta al fallar una lectura.

## El firmware del C6

Según la comunidad, la placa trae ESP-Hosted **2.3.0**, y con una biblioteca más nueva la conexión
puede cortarse en bucle ([fuentes](HARDWARE_TARGET.md#fuentes)). La consola enseña la versión en
*Configuración → Red* y recomienda actualizar por debajo de la 2.12.

**Prueba primero con el firmware que trae.** Solo si falla:

1. Conecta un adaptador USB-serie de **3,3 V** al puerto serie del C6, en el conector `JP1`. Está en la
   placa: hay que abrir la carcasa.
2. Pon el C6 en modo de descarga y **guarda antes el firmware que trae**:
   `esptool --chip esp32c6 --port COMx read_flash 0 0x400000 c6_original.bin`
3. Graba el nuevo:
   `esptool --chip esp32c6 --port COMx write_flash 0 sunplay/bin/esp32-c6-2.13.1.bin`

La consola no puede cambiar este firmware por su cuenta. El archivo es ESP-Hosted sin cambios, compilado
con `tools/modulo_c6.sh`. **No se ha probado en la placa**, y las patillas de `JP1` no las he verificado:
confírmalas en el esquema antes de conectar nada.

## Qué se ha comprobado

| Prueba | Cómo | Resultado |
|---|---|---|
| Compilación con ESP-IDF 5.5.5 | Firmware completo | Bien |
| C6 ausente, lento, mudo, que se reinicia una vez o siempre; enlace perdido; ráfaga de fallos | Simulado | Bien |
| Clave mala, router que corta, avisos atrasados, poca memoria, fusible | Simulado | Bien |
| La interfaz no espera a la radio | 20 vueltas en menos de 50 ms con un C6 que tarda 400 ms | Bien |
| Jugar con la red encendida, y C6 que cae en plena partida | Simulado | Bien |
| Memoria (ASAN) y carreras entre tareas (TSAN) | Grupo `red` | Sin avisos |
| **Wi-Fi, SDIO y C6 reales** | — | **Pendiente: hace falta la placa** |

La simulación prueba las decisiones, no el controlador: `wifi.cpp` y ESP-Hosted solo están compilados
y revisados. Las pruebas físicas están en [SUNPLAY_PLACA.md](SUNPLAY_PLACA.md).
