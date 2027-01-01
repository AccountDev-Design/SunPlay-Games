# GTA Retro P4

Juego 3D de mundo abierto, con arte, música y motor propios, para la placa
**GUITION JC4880P443C** (ESP32-P4, pantalla de 4,3" y 480×800). Proyecto personal,
sin relación con Rockstar Games ni con Take-Two.

**Estado:** el juego está completo y probado en simulación. El firmware compila y
está listo para grabar, pero **todavía no se ha probado en la placa**: los 30
fotogramas por segundo son una estimación, no una medida.

![Capturas del simulador, a la resolución real de 320×180](docs/img/juego.png)

> **Novedad:** [SunPlay OS](sunplay/README.md), un sistema de consola para la misma placa que instala este
> juego como paquete. Lo de aquí debajo sigue valiendo para el juego solo.
>
> **Segundo juego:** [NEON REQUIEM](docs/11_neon_requiem.md), supervivencia cyberpunk. Copia
> `sunplay/bin/neon-requiem-1.1.1.spg` a una memoria USB e instálalo desde SunPlay OS. Probado solo en simulación.
>
> **Tercer juego:** [GTA VI The Single Edition](docs/13_gta_vi_single_edition.md), mundo abierto de 14 km² con campaña y
> voces. Copia `sunplay/bin/gta-vi-single-edition-1.7.0.spg` a una memoria USB. Probado solo en simulación.

> **Cuarto juego:** [GTA Lima City](docs/24_gta_lima_city.md), seis distritos de Lima Este a escala real, unidos en un solo mapa, y la vida
> de Mateo Salazar en 62 misiones. Es la continuación de GTA San Juan de Lurigancho Stories y abre sus partidas. Copia
> [`gta-lima-city-2.0.0.spg`](https://github.com/AccountDev-Design/SunPlay-Games/releases/download/gta-lima-city-2.0.0/gta-lima-city-2.0.0.spg) a una memoria USB
> ([si el enlace aún no responde](docs/24_gta_lima_city.md#descargar)). Probado solo en simulación.

## Llevarlo a la placa

```
pip install esptool pyserial
python tools/preparar_usb.py        # copia el juego a una memoria USB en FAT32
python tools/grabar.py              # copia de seguridad de la placa y grabación
```

Grabar **sustituye lo que tenga la placa ahora**. El script guarda antes los 16 MB
y pide confirmación; se vuelve atrás con `--restaurar`. Ninguna herramienta formatea
unidades ni toca tus otros archivos.

La guía paso a paso, con qué comprobar y qué hacer si algo falla, está en
**[docs/grabar_en_la_placa.md](docs/grabar_en_la_placa.md)**.

## Qué hay en el juego

Bahía Aurora: 2 km² con centro, barrios, puerto, playa y montaña. Dani vuelve a la
ciudad para sacar adelante la mensajería de su familia.

- 8 misiones, repartos, taxi, cuatro circuitos y 10 lugares por descubrir.
- 12 tipos de vehículo, tráfico con semáforos, 6 líneas de autobús y peatones.
- Criminalidad y policía: testigos, cinco estrellas, persecuciones, robos de coches y
  detenciones. Todo de fantasía y sin sangre.
- 15 locales con interior; dinero, ropa, coches, gasolina y taller.
- Día de 24 minutos, cinco climas, GPS, mapa y guardado automático.

| Tecla | A pie | En coche |
|---|---|---|
| W A S D | Caminar | Conducir |
| Ratón, rueda | Cámara, zoom | Cámara, zoom |
| Mayús · Espacio | Correr · Saltar | — · Freno de mano |
| Ratón izq. · der. | Golpear · Cubrirse | — |
| E | Usar, hablar, entrar | Usar |
| F | Subir, o robar un coche ocupado | Bajar |
| H · L · C | — | Bocina · Luces · Mirar atrás |
| V · B · R | Vista · Cámara de cine · Centrar | Igual |
| M · P · Esc | Mapa · Teléfono · Pausa | Igual |
| F3 | Medidor de rendimiento | Igual |

Todo se puede cambiar en *Controles*. Los menús también funcionan tocando la
pantalla.

## Documentos

| Documento | Contenido |
|---|---|
| [Grabar y probar](docs/grabar_en_la_placa.md) | Guía para la primera vez y lista de pruebas físicas |
| [06 Informe del juego](docs/06_informe_juego.md) | Fases 3 a 10: hecho, probado, estimado y pendiente |
| [11 NEON REQUIEM](docs/11_neon_requiem.md) | El segundo juego: controles, estado real, coste estimado y pruebas físicas |
| [13 GTA VI The Single Edition](docs/13_gta_vi_single_edition.md) | El tercer juego: controles, estado real, coste estimado, límites y pruebas físicas |
| [15 GTA VI: acciones](docs/15_gta_vi_acciones.md) | Animaciones, puertas, atracos, investigación y multas |
| [16 GTA VI: física](docs/16_gta_vi_fisica.md) | Neumáticos, choques, daños, niveles, medidor y banco de pruebas |
| [17 GTA VI: accidentes](docs/17_gta_vi_accidentes.md) | Vuelcos, personas despedidas, salud, cámara lenta, sonidos de impacto y pruebas |
| [18 GTA VI: población](docs/18_gta_vi_poblacion.md) | Los 3.500 vehículos y los 6.000 vecinos |
| [19 GTA VI: la calle](docs/19_gta_vi_calle.md) | Multitud a la vista, voces, subtítulos, resolución fija y pruebas |
| [20 GTA VI: lo lejano y la resolución](docs/20_gta_vi_lejos_y_resolucion.md) | Orientación y detalle de lo lejano, siete resoluciones, conversaciones privadas y red de la policía |
| [21 GTA VI: policía](docs/21_gta_vi_policia.md) | Qué fuerza usan, pistola, estados de los agentes, helicópteros y descenso con cuerdas |
| [22 GTA VI: resolución global](docs/22_gta_vi_resolucion_global.md) | Una sola resolución para todo, cuánto cuesta cada una, qué frena y pruebas físicas |
| [23 GTA VI: hacia los 30 estables](docs/23_gta_vi_30_fps.md) | Qué frenaba el motor, qué se ha cambiado, tiempos de antes y después y qué falta |
| [24 GTA Lima City](docs/24_gta_lima_city.md) | El cuarto juego: controles, estado real, qué falta, pruebas físicas y cómo se compila |
| [25 Lima City: el mapa](docs/25_gta_lima_mapa.md) | Fuentes, licencias, qué es exacto y qué estimado, sectores, puentes y Línea 1 |
| [26 Lima City: la historia](docs/26_gta_lima_historia.md) | Personajes, 62 misiones, favores, decisiones y voces |
| [27 Lima City: memoria y rendimiento](docs/27_gta_lima_rendimiento.md) | Tiempos estimados, PSRAM y banco de medida |
| [28 Lima City: qué se reutiliza](docs/28_gta_lima_reutilizacion.md) | Auditoría, inventario, vecinos, tráfico, sonido y licencias |
| [29 Lima City: registro de cobertura](docs/29_gta_lima_cobertura.md) | Qué hay construido de cada distrito, calle, barrio y negocio, y qué falta |
| [30 Lima City: plan maestro](docs/30_gta_lima_plan_maestro.md) | Los 50 distritos por etapas y cómo crece el mapa sin rehacer lo hecho |
| [10 Criminalidad y policía](docs/10_criminalidad.md) | Reglas, pruebas y lo que falta probar en la placa |
| [07 Arquitectura](docs/07_arquitectura.md) | Cómo está organizado el código y cómo ampliarlo |
| [Registro](docs/registro.md) | Problemas con su solución, decisiones y checkpoints |
| [01 Hardware](docs/01_auditoria_hardware.md) · [02 Motor](docs/02_motor_3d.md) · [03 Viabilidad](docs/03_viabilidad.md) | Estudio previo |
| [04 Referencias visuales](docs/04_referencias_visuales.md) · [05 Fase 2](docs/05_informe_fase2.md) | Arte y benchmark gráfico |

## Carpetas

| Carpeta | Contenido |
|---|---|
| `core/` | Motor de dibujo, modelos y paquetes de recursos |
| `game/` | El juego. No depende de la placa |
| `firmware/` | Proyecto ESP-IDF: `main/` el juego, `benchmark/` el medidor de la fase 2, `components/placa/` pantalla, táctil y sonido |
| `sunplay/` | [SunPlay OS](sunplay/README.md): el sistema de consola |
| `datos/` | El contenido del juego, comprimido |
| `tools/` | Simulador, generadores del mundo y del sonido, herramientas de PC |
| `tests/`, `bench/` | Pruebas automáticas y escena de medida |

## Compilar

Firmware, con ESP-IDF 5.5 activado (terminal, o la extensión de VS Code abriendo la
carpeta `firmware`). **No compila con Arduino IDE.**

```
tools/build_firmware.sh juego          # firmware/bin/gta-retro-p4.bin
```

Simulador y pruebas, en Linux con `g++`:

```
make -C tools/sim -j4
build/sim/pruebas                      # guardado e instalación con averías
build/sim/prueba_crimen CARPETA_USB    # criminalidad y policía, 15 escenarios
python tests/test_preparar_usb.py
tools/build_bench.sh test /tmp/gp4     # estabilidad de imagen
```

Avisos de terceros en [NOTICE](NOTICE).
