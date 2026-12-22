# Instrucciones para una sesión de Claude Code en el PC de la placa

Para la sesión que tiene la placa y la memoria USB al alcance. Objetivo: dejar GTA
Retro P4 funcionando en la placa y documentar **resultados reales**. La persona no
quiere ejecutar scripts: hazlo tú y pídele solo conexiones, miradas a la pantalla y
permisos.

## Reglas

- **No formatees nunca** una unidad ni borres archivos suyos. Si la memoria no está
  en FAT32 con MBR, explica qué hay dentro y pide otra memoria o permiso expreso.
- Antes de escribir en la memoria USB, enseña letra, capacidad, formato y espacio
  libre, y pide que confirme que es esa.
- Antes de grabar, haz la copia de los 16 MB y pide permiso: se sustituye lo que
  tenga la placa.
- `--si` salta la pregunta de los scripts. Úsalo solo después de un sí en el chat.
- Etiqueta cada resultado: **hardware**, **simulación** o **compilado**. Una captura
  por cable demuestra lo que calcula la placa, no lo que enseña el panel.

## Pasos

1. **Proyecto.** Clona `https://github.com/AccountDev-Design/SunPlay-Games`, rama
   `claude/kind-ptolemy-wojtxg`, y `python -m pip install esptool pyserial`.
2. **Memoria USB**, conectada al PC: `python tools/preparar_usb.py`. Para elegir sin
   preguntas: `--carpeta E:\ --si`; en ese caso comprueba tú antes que es FAT32 y MBR
   (`Get-Volume`, `Get-Partition`, `Get-Disk`). Al acabar, `--comprobar`.
3. **Placa**, conectada por el conector que crea un puerto COM:
   `python tools/placa.py detectar`. Sigue solo si dice `sirve: True` (ESP32-P4 de
   revisión 1.x y 16 MB). Si el chip es de revisión 3, el firmware no vale.
4. **Copia y medidor gráfico**, que no necesita la memoria USB:
   `python tools/grabar.py --benchmark --si --segundos 200`. Al terminar, guarda
   `resultado_placa.txt`. Compara cada imagen con la simulada, bit a bit, y da tiempos
   reales. Pregunta si la pantalla se ve bien.
5. **Juego:** pasa la memoria al otro conector de la placa y ejecuta
   `python tools/grabar.py --sin-copia --si --segundos 20`.
6. **Prueba automática:** `python tools/placa.py prueba --minutos 10`. Deja informe,
   capturas y registro en `pruebas_placa/FECHA/`.
7. **Lo que hay que mirar o tocar.** Pide a la persona:
   - pantalla: giro correcto, colores, sin cortes ni parpadeos (*Prueba de la placa →
     Patrón de imagen*);
   - tono de prueba y música;
   - tocar las cuatro esquinas;
   - sacar la memoria jugando y volver a ponerla.
8. **Teclado y ratón.** Van en el conector del PC, así que la placa se queda sin cable:
   corriente por un cable OTG en Y o batería, y resultado contado por la persona. El
   modo de concentrador se prueba con el PC conectado:
   `python tools/placa.py orden "modo_usb 1"`, con memoria y teclado en un hub en el
   conector rápido; `estado` y `placa` dicen qué ha detectado.
9. **Documenta** en `docs/08_resultados_placa.md` y sube los informes a la rama. No
   crees un *pull request*.

## Órdenes sueltas

```
python tools/placa.py orden "estado"         tiempos, memoria, pantalla actual
python tools/placa.py orden "placa"          USB, táctil, sonido, errores de imagen
python tools/placa.py foto captura.png
python tools/placa.py tecla W+MAYUS 2000
python tools/placa.py orden "ir 1154 545 90"    también hora H, clima 0-4, conducir MIN
```

La lista completa está en `game/remote.h` y `game/remote.cpp`. Solo contesta si el PC
estaba conectado **al encender** la placa. Cierra Arduino IDE y otros monitores serie:
dos programas no pueden usar el puerto a la vez.

## Corregir y volver a probar

- El juego está en `game/`; lo que depende de la placa, en `firmware/main/` y
  `firmware/components/placa/`. Lee antes [07 Arquitectura](07_arquitectura.md) y los
  síntomas de [Grabar y probar](grabar_en_la_placa.md).
- Compilar necesita **ESP-IDF 5.5** (`tools/build_firmware.sh juego` o la extensión de
  VS Code). Pesa varios GB: pide permiso antes de instalarlo. También puede compilar
  la sesión de la nube si subes el informe a la rama.
- Un cambio cada vez, volver a grabar con `--sin-copia` y repetir la prueba afectada.
