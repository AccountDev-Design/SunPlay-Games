# 02 · Elección del motor 3D

**Decisión: motor de dibujo propio**, en `core/`, con ideas de a3d. Ninguno de los
tres motores existentes llega a 30 FPS con la escena que pide el encargo. El más
rápido se queda en el doble del presupuesto y no tiene niebla ni color por objeto.

## Cómo se midió

- La **misma escena** en todos: coche con interior y cristales, edificios con
  ventanas y puertas, carretera, personas con esqueleto, tráfico y vegetación.
- Tres densidades y cinco recorridos de cámara, a 320×180.
- Código compilado con el compilador de Espressif para el P4 y ejecutado en QEMU,
  que cuenta **instrucciones exactas**. No mide esperas de memoria: sirve para
  comparar motores, no para afirmar FPS.
- Datos completos en [`data/fase2_motores_qemu.txt`](data/fase2_motores_qemu.txt).
  Se repite con `tools/get_engines.sh` y `tools/build_compare.sh`.

## Resultado

Millones de instrucciones por imagen, media de los cinco recorridos
(**simulación**). El presupuesto para 30 FPS ronda los 12 millones en total, y
hay que dejar parte para el juego.

| Motor | Pequeña | Media | Densa | Licencia |
|---|---:|---:|---:|---|
| Jet `601143f` | 37,8 | 46,8 | 48,2 | MIT |
| NICE_GFX_3D `26fc7b9` | 28,1 | 35,1 | 36,5 | Apache-2.0 |
| a3d `c007e42` (0.9.4) | 15,6 | 19,3 | 20,2 | Apache-2.0 |
| **Propio** | **8,2** | **10,3** | **11,0** | — |

El motor propio incluye además cielo con nubes y niebla. Con los recursos ya
empaquetados y sus niveles de detalle baja a 6,6 / 8,4 / 9,5.

![Los cuatro motores en la misma toma](img/fase2_motores.png)

## Motivo de cada descarte

| Motor | A favor | En contra |
|---|---|---|
| **NICE_GFX_3D** | Imagen correcta, buen soporte de formatos y materiales | Tres veces el coste del propio; versión 0.1 |
| **a3d** | El más rápido de los tres, buen código, dos núcleos | Casi el doble de coste; sin niebla y sin tinte sobre textura: coches y ropa salen grises |
| **Jet** | Ligero, pensado para micros | El más caro aquí; el terreno tapa la calzada y falla el recorte junto a la cámara |

Vistos sobre el papel y **no medidos**:

| Proyecto | Motivo |
|---|---|
| [esp32_3d_engine](https://github.com/andresragot/esp32-p4-library) | Sin texturas ni memoria de profundidad: ordena caras de lejos a cerca |
| [TinyGL](https://github.com/C-Chads/tinygl) | Imita OpenGL clásico y está ajustado para PC |
| [EmberGL](https://github.com/EmberGL-org/EmberGL) | Solo rasteriza: escena, esqueletos y recursos habría que escribirlos igual |

Una limitación honesta: cada motor se usó a través de un adaptador escrito para
esta escena. Un experto en uno de ellos podría sacarle algo más, pero no el
factor de 2 a 5 que falta.

## Qué hace distinto el motor propio

- **La luz es una lectura de tabla.** Cada textura tiene 64 colores ya calculados
  para 32 niveles de luz. Iluminar un píxel no cuesta multiplicaciones, y cambiar
  de hora del día es recalcular tablas, repartido entre varios frames.
- **Descarta por grupos.** Los modelos van en grupos de hasta 200 vértices: los que
  no se ven, o dan la espalda, no llegan a transformarse.
- **Dos núcleos sin esperas.** Uno rellena desde arriba y otro desde abajo hasta
  encontrarse.
- **Limpieza garantizada.** El último paso escribe todos los píxeles sin geometría
  y pone la profundidad a cero. No puede quedar un resto del frame anterior.
- **Trabajo pesado en el PC.** Sombra ambiental, niveles de detalle y fachadas
  lejanas se calculan al empaquetar.
