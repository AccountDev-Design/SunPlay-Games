# 05 · Informe de la Fase 2: benchmark gráfico

| Parte | Estado |
|---|---|
| Motor de dibujo y arte de prueba | **Simulación**: probado en PC y en QEMU |
| Firmware para la placa | **Compilado**, sin probar |
| Rendimiento real | **Pendiente**: hace falta grabarlo en la placa |

La fase **no se da por terminada** hasta tener la medida física.

## Implementado

- Escena con todo lo que pide la sección del benchmark: coche con carrocería,
  cristales, ruedas e interior; edificios con ventanas, puertas y toldos; carretera
  en perspectiva; personas con esqueleto; cámara libre; texturas; luz; y tráfico.
- Tres densidades y cinco recorridos: coche, órbita, giro rápido (unos 300°/s),
  calle y vista alta.
- Motor propio: ver [02](02_motor_3d.md).
- Paquete de recursos con suma de comprobación: 54 texturas, 82 mallas, 2,1 MB.
- Firmware: doble framebuffer, escalado por PPA, cambio de imagen con el refresco,
  dos núcleos, tabla de resultados en pantalla y cámara con el dedo.

| Fichero | Función |
|---|---|
| `core/src/gfx.cpp`, `gfx_raster.cpp` | Geometría, luz y cielo; relleno de triángulos |
| `core/src/vehicles.cpp`, `buildings.cpp`, `human.cpp`, `textures.cpp` | Arte original |
| `core/src/bake.cpp`, `pack.cpp`, `tools/pack.cpp` | Preparación en el PC y carga |
| `bench/bench_scene.cpp`, `report.cpp` | Escena y resultados |
| `firmware/components/placa/board.cpp`, `main.cpp` | Placa y programa de medida |
| `tests/test_gfx.cpp` | Pruebas automáticas |

## Pruebas

Todas comparan imágenes completas, bit a bit, y pasan. También pasan con detector
de accesos inválidos a memoria (ASan y UBSan).

| # | Prueba | Fallo que busca |
|---|---|---|
| 1 | Cámara inmóvil, 60 frames | Parpadeo |
| 2 | Secuencia larga contra motor recién creado con memoria sucia | Restos de otros frames |
| 3 | Giros de 360° lentos y rápidos, cámara dentro de objetos | Texturas o profundidad corruptas |
| 4 | Uno y dos núcleos; 1, 6 y 15 franjas | Carreras entre núcleos, costuras |
| 5 | Mirar al suelo desde ángulos aleatorios | Grietas entre triángulos |
| 6 | Memoria de triángulos llena | Corrupción al desbordar |
| 7 | Cambio de luz repartido entre frames | Saltos de iluminación |
| 8 | Paquetes dañados o cortados | Aceptar datos corruptos |

Además, el **código compilado para el firmware** se ejecutó en QEMU: las 15 tomas
salen idénticas. La placa repite esa comparación al arrancar.

Lo que ninguna simulación cubre: pantalla, PPA, táctil, velocidad de la PSRAM y
desgarros de imagen.

## Rendimiento

Instrucciones por imagen, en millones, con animación incluida (**simulación**).
Datos en [`data/fase2_motor_propio_qemu.txt`](data/fase2_motor_propio_qemu.txt).

| Densidad | Coche | Órbita | Giro | Calle | Vista | Media | Pico |
|---|---:|---:|---:|---:|---:|---:|---:|
| Pequeña | 6,5 | 6,6 | 6,0 | 6,2 | 7,8 | 6,6 | 7,9 |
| Media | 8,2 | 8,2 | 7,4 | 8,1 | 9,9 | 8,4 | 10,2 |
| Densa | 9,7 | 8,8 | 8,7 | 9,2 | 11,4 | 9,5 | 11,5 |

Traducido a tiempo, entre 18 y 26 ms por imagen de media. Es una **estimación**:
el cálculo y su margen están en [03](03_viabilidad.md).

## Memoria

| Uso | Tamaño | Dónde |
|---|---:|---|
| Imagen de trabajo con profundidad | 225 KB | Interna |
| Código y datos del firmware | 107 KB | Interna |
| Triángulos del frame | 469 KB | PSRAM |
| Tablas de luz | 488 KB | PSRAM |
| Recursos | 2,1 MB | PSRAM |
| Dos framebuffers | 1,5 MB | PSRAM |
| Binario completo en flash | 2,6 MB | Flash |

## Limitaciones conocidas

- La escena es un 20 % más oscura que las referencias de día y la calle resulta
  encajonada. La lista de cambios está en [04](04_referencias_visuales.md).
- El capó de los coches queda algo en cuña y las personas tienen poco detalle en
  la cara. Se corrige al ampliar el arte.
- No hay descarte por oclusión: se dibuja lo que tapa un edificio.
- Los edificios pasan de unos 2000 triángulos a menos de 80 en un solo salto. El
  cambio puede notarse al acercarse.

## Próximos pasos

1. Grabar el firmware y enviar una foto de las dos páginas de resultados.
2. Corregir lo que aparezca y ajustar la estimación con los datos reales.
3. Probar el USB: K400+ solo, disco solo y los dos a la vez.
4. Fase 3: control del personaje, cámara con colisiones y conducción, en una
   manzana de prueba.
