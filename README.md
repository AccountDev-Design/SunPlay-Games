# GTA Retro P4

Juego 3D de mundo abierto, con arte y motor propios, para la placa **GUITION
JC4880P443C** (ESP32-P4, pantalla de 4,3" y 480×800). Proyecto personal, sin
relación con Rockstar Games ni con Take-Two.

**Estado: Fase 2 de 10.** El motor de dibujo y el benchmark están hechos y
probados en simulación. El firmware compila, pero **todavía no se ha probado en
la placa**. Hasta tener esa medida no se construye la ciudad.

![Escena del benchmark, dibujada por el motor en 320×180](docs/img/fase2_escena.png)

## Probarlo en la placa

Grabar **sustituye lo que tenga la placa ahora** (por ejemplo, FlexOS). El script
hace antes una copia completa de los 16 MB y pide confirmación.

```
pip install esptool pyserial
python tools/grabar.py
```

La prueba dura unos dos minutos y termina con dos pantallas de resultados que se
alternan. Con una foto de cada una basta para seguir. Después, al tocar la
pantalla, se puede girar la cámara con el dedo.

Para volver a lo que había: `python tools/grabar.py --restaurar copias/placa_FECHA.bin`

Más detalle y problemas frecuentes: [docs/grabar_en_la_placa.md](docs/grabar_en_la_placa.md)

## Documentos

| Documento | Contenido |
|---|---|
| [01 Auditoría de hardware](docs/01_auditoria_hardware.md) | Qué tiene la placa y qué está comprobado |
| [02 Elección del motor 3D](docs/02_motor_3d.md) | NICE_GFX_3D, a3d y Jet medidos con la misma escena |
| [03 Viabilidad](docs/03_viabilidad.md) | Qué cabe del encargo, qué hay que recortar y qué falta por medir |
| [04 Referencias visuales](docs/04_referencias_visuales.md) | GTA VI y vida real, por separado |
| [05 Informe de la Fase 2](docs/05_informe_fase2.md) | Implementado, pruebas, rendimiento, errores y próximos pasos |
| [Registro](docs/registro.md) | Problemas con su solución, y checkpoints |

## Carpetas

| Carpeta | Contenido |
|---|---|
| `core/` | Motor de dibujo, modelos y paquete de recursos. No depende de la placa |
| `bench/` | Escena de prueba, resultados y comparativa de motores |
| `firmware/` | Proyecto ESP-IDF. `main/` el juego, `benchmark/` el medidor de la fase 2, `components/placa/` lo único que conoce los pines |
| `tools/` | Empaquetador de arte, simulación, capturas y grabación |
| `tests/` | Pruebas automáticas de estabilidad gráfica |

## Compilar

En Linux, con g++ (PC) y `qemu-system-riscv32` más el compilador de Espressif (simulación):

```
tools/build_bench.sh test  /tmp/gp4     # ocho pruebas de estabilidad grafica
tools/build_bench.sh asan  /tmp/gp4     # las mismas, buscando accesos invalidos
tools/build_bench.sh qemu  /tmp/gp4     # instrucciones RISC-V por frame
```

Firmware, con ESP-IDF 5.5 activado (también desde la extensión de VS Code,
abriendo la carpeta `firmware`; en una sesión en la nube, `. tools/idf_env.sh`):

```
tools/build_firmware.sh
```

Avisos de terceros en [NOTICE](NOTICE).
