# SunPlay OS: compilar, grabar y probar

## Grabar sin compilar

Hace falta Python 3.8 o más, este repositorio y una memoria USB en **FAT32 con tabla MBR**.

1. `pip install esptool pyserial`
2. `python sunplay/tools/preparar_juego.py` y copia `build/gta-retro-p4-1.0.0.spg` a la memoria.
3. Conecta el PC al conector USB **lento** (el que aparece como puerto COM).
4. `python tools/grabar.py --sunplay`

El script guarda antes los 16 MB de la placa en `copias/` y pide que escribas `si`. **Sustituye el
sistema actual, por ejemplo Flex OS, y sus ajustes.** Para volver atrás:
`python tools/grabar.py --restaurar copias/placa_FECHA.bin`

Si no conecta: mantén BOOT, pulsa RESET, suelta BOOT y repite.

## Actualizar desde el PC

Es la única forma de cambiar el firmware. Conecta el PC al conector USB lento y repite la grabación con
el `sunplay-os.bin` nuevo:

```
python tools/grabar.py --sunplay
```

Se conservan los juegos, los perfiles y las partidas. **Se borran los ajustes de la consola, incluida la
red Wi-Fi**, y hay que volver a ponerlos. El firmware del ESP32-C6 va aparte y normalmente no hace falta
tocarlo: [cuándo y cómo](CONECTIVIDAD_C6.md#el-firmware-del-c6).

## Compilar

No compila con Arduino IDE. Con **ESP-IDF 5.5** activado, en Linux o WSL:

```
sunplay/tools/construir.sh           # firmware y juego, en sunplay/bin
```

En Windows, con la extensión de ESP-IDF para VS Code: ejecuta `python sunplay/tools/dependencias.py` y
abre la carpeta `sunplay/firmware`.

| Opción | Para qué |
|---|---|
| `-DSUNPLAY_STORE_URL=https://…` | Servidor de la tienda de fábrica |
| `-DSUNPLAY_PUBLIC_KEY=<128 hex>` | Reconocer como oficiales los paquetes firmados |
| `--clave privada.pem` (la primera) | Firmar los paquetes. `tools/spg.py clave` crea la clave |

## Probar en el PC

```
make -C sunplay -j4 && make -C sunplay pruebas     # 20 grupos, medio minuto
make -C sunplay SAN=1 pruebas                      # con detector de errores de memoria
sunplay/tests/spx/juego.sh                         # el módulo real del juego, en QEMU
```

## Pruebas físicas

En este orden: cada bloque depende del anterior. `python tools/grabar.py --ver` enseña los mensajes y los
guarda en `resultado_placa.txt`.

### 1. Arranque

| Prueba | Bien si |
|---|---|
| Encender sin nada conectado | Logotipo y launcher en horizontal, sin rayas ni parpadeos |
| Tocar las cuatro esquinas | Responde donde se toca |
| *Sistema* | Dice ESP32-P4 rev. 1.x, 16 MB y 32 MB |
| Dejarlo 30 minutos en el launcher | Sin reinicios; la memoria interna libre no baja |

### 2. Unidades y mandos

| Prueba | Bien si |
|---|---|
| Memoria USB en el conector rápido | Aparece con su nombre y espacio |
| Teclado y ratón en el lento, sin PC | Funcionan a la vez |
| Las tres cosas en un concentrador | Avisa, se reinicia una vez y funcionan |
| MicroSD puesta antes de encender | Aparece |
| MicroSD puesta después | Aparece al pulsar *Buscar* |
| Sacar la memoria mientras copia | Avisa, y no se cuelga |
| SSD o disco, con alimentación propia | Aparece. Sin ella puede faltar corriente |

### 3. Juego

| Prueba | Bien si |
|---|---|
| Instalar GTA Retro P4 en la memoria | Verifica y aparece en la biblioteca |
| Quitar la corriente a media instalación | Al volver, no queda un juego a medias |
| Jugar 10 minutos | **Es la prueba clave:** ejecuta el módulo desde PSRAM. Imagen y sonido fluidos |
| Ctrl + Mayús + Esc: reanudar, guardar y salir | Vuelve al launcher y la partida sigue ahí |
| Abrir y cerrar el juego 10 veces | La memoria libre no baja |

### 4. Wi-Fi

Hazlo con la MicroSD **sin** poner. Después repite todo con ella puesta.

| Prueba | Bien si |
|---|---|
| Encender el Wi-Fi | Sale la versión del módulo en *Configuración → Red* |
| Buscar redes | Aparecen, y los menús no se paran mientras tanto |
| Clave equivocada | "Contraseña incorrecta", sin reinicios |
| Clave correcta (red de 2,4 GHz) | Conecta, da la IP y pone la hora |
| Reiniciar la consola | Se conecta sola |
| Apagar el router 2 minutos y encenderlo | Se recupera sola |
| Abrir y cerrar el juego 5 veces con Wi-Fi | Sin reinicios inesperados; vuelve la red |
| Encender y apagar el Wi-Fi 20 veces | La memoria libre no baja |
| Dejarlo conectado una noche | Sigue conectado |

Un reinicio al abrir el juego después de usar la red puede ser normal: la consola lo hace si falta
memoria interna, y el juego se abre solo.

### 5. Actualizar y recuperar

| Prueba | Bien si |
|---|---|
| Volver a grabar desde el PC con juegos y partidas dentro | Arranca, y juegos y partidas siguen ahí |
| Provocar tres arranques fallidos | Entra en recuperación |

Graba el C6 solo si el Wi-Fi falla: [cómo y riesgos](CONECTIVIDAD_C6.md#el-firmware-del-c6).

## Qué mandarme

`resultado_placa.txt`, el número de la prueba que falla y una foto de *Sistema* o de *Red*. Los mensajes
que empiezan por `red:` dicen por qué se cortó la conexión.
