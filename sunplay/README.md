# SunPlay OS 1.0

Sistema de consola para la placa **GUITION JC4880P443C_I_W_Y** (ESP32-P4 y ESP32-C6): biblioteca,
instalador de juegos, tienda, partidas, perfiles, menú rápido y recuperación.
GTA Retro P4 es su primer juego y va en un paquete aparte. [NEON REQUIEM](../docs/11_neon_requiem.md) es el
segundo y ya está construido: `bin/neon-requiem-1.1.1.spg`. [GTA VI The Single Edition](../docs/13_gta_vi_single_edition.md)
es el tercero: `bin/gta-vi-single-edition-1.7.0.spg`. [GTA Lima City](../docs/24_gta_lima_city.md)
es el cuarto. Pasa de los 100 MB que admite el repositorio y se reparte entero en GitHub Releases:
[`gta-lima-city-2.0.0.spg`](https://github.com/AccountDev-Design/SunPlay-Games/releases/download/gta-lima-city-2.0.0/gta-lima-city-2.0.0.spg).
Cómo se descarga y cómo se publica una versión: [Descargar](../docs/24_gta_lima_city.md#descargar) y [Publicar](../docs/24_gta_lima_city.md#publicar-una-versión).

**Estado:** compilado y probado en simulación. **Todavía no se ha encendido en la placa.**

## Llevarlo a la placa

```
pip install esptool pyserial
python sunplay/tools/preparar_juego.py       # crea build/gta-retro-p4-1.0.0.spg
python tools/grabar.py --sunplay             # copia de seguridad de la placa y grabación
```

Copia el `.spg` a una memoria USB en FAT32, conéctala y elige *Instalar o agregar juego*. No hace falta
compilar. El sistema se actualiza igual, desde el PC: la consola no se actualiza sola. Pasos, pruebas y soluciones en [docs/SUNPLAY_PLACA.md](../docs/SUNPLAY_PLACA.md).

## Documentos

| Documento | Contenido |
|---|---|
| [Arquitectura](../docs/SUNPLAY_ARQUITECTURA.md) | Piezas, carpetas, formatos, API de juegos, dependencias y límites |
| [Compilar, grabar y probar](../docs/SUNPLAY_PLACA.md) | Construcción, grabación y plan de pruebas físicas |
| [Conectividad](../docs/CONECTIVIDAD_C6.md) | Auditoría de Flex OS, enlace con el C6 y errores corregidos |
| [Hardware](../docs/HARDWARE_TARGET.md) | Patillas, alimentación, memoria y fuentes |

## Atajos

| Tecla | Acción |
|---|---|
| Flechas, Intro, Esc | Moverse, aceptar, volver |
| Ctrl + Mayús + Esc | Menú rápido, también dentro de un juego |

El ratón y la pantalla táctil hacen lo mismo.
