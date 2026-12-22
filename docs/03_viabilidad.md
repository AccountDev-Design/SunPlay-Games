# 03 · Viabilidad

> Estudio previo, hecho antes del juego. Las estimaciones con el juego completo
> están en el [informe](06_informe_juego.md).

**Conclusión: el proyecto es viable con 30 FPS como objetivo realista**, a
condición de que la placa confirme la estimación. Lo que decide es el benchmark
físico, que está listo y sin ejecutar.

## Tiempo por imagen

Estimación, **no medida en la placa**. Parte de las instrucciones contadas en
QEMU, 1,7 ciclos por instrucción y un segundo núcleo que aporta ×1,75. Esos dos
factores salen de comparar en simulación un modelo con los tiempos que a3d
publica para un ESP32-P4 real. El error puede rondar el 30 %.

| Escena | Media | Peor recorrido | Margen hasta 33,3 ms |
|---|---:|---:|---:|
| Pequeña | 18 ms | 21 ms | 15 ms |
| Media | 23 ms | 27 ms | 10 ms |
| Densa | 26 ms | 31 ms | 7 ms |

En ese margen tienen que caber física, tráfico, NPC y sonido. En la escena densa
queda justo, y con un 30 % de error en contra no cabría.

| Si la placa da | Decisión |
|---|---|
| Media por debajo de 25 ms | Seguir como está previsto |
| Entre 25 y 33 ms | Seguir, con menos geometría en el primer nivel de detalle y descarte por oclusión |
| Más de 33 ms | Optimizar antes de la Fase 3, o bajar la imagen interna |

## Qué cabe del encargo

| Petición | Viabilidad | Cómo |
|---|---|---|
| Mundo de 2 000 000 m², 200 sectores | Sí | Por sectores, desde USB; nunca entero en RAM |
| 320×180 a pantalla sin deformar | Sí | PPA ×2,5 exacto |
| Coches y personas detallados | Sí, los cercanos | Un coche baja de unos 1100 triángulos a 220 según la distancia; una persona, de 990 a 195 |
| 8–12 coches cerca y 4–8 a media distancia | Probable | La escena densa ya mueve 12 y tiene 9 aparcados |
| Edificios sin repetir | Sí, con método | Componentes combinados y comprobación automática de duplicados |
| Interiores | Sí | Se carga uno al entrar |
| Día, noche y clima | Sí | Cambiar la luz es recalcular tablas |
| Lluvia, reflejos en el suelo | Con límite | Baratos y medidos uno a uno |
| Iluminación global, reflejos reales, sombras dinámicas de edificios | **No** | No hay potencia. Se sustituyen por sombra ambiental precalculada, reflejo de cielo en coches y sombras de contacto |
| Parecido directo a GTA VI | **No** | Juega a 30 FPS en consolas miles de veces más rápidas. Se toman composición, color y densidad, no el nivel de imagen |
| Disco USB y teclado a la vez | Sin saber | Ver el límite de concentradores en [01](01_auditoria_hardware.md) |

## Memoria (PSRAM, 32 MB)

| Uso | Reserva |
|---|---:|
| Framebuffers de pantalla, 2 | 1,5 MB |
| Tablas del motor | 1,2 MB |
| Recursos comunes: coches, personas, texturas | 6 MB |
| Sectores cargados, 9 activos y 9 de reserva | 14 MB |
| Interior actual | 1,5 MB |
| Audio y partida | 2 MB |
| Libre | unos 5 MB |

Referencia: todo el arte del benchmark ocupa 2,1 MB, con 8 edificios, 5 coches y
6 personas. Son cifras de reparto, no medidas.

## Riesgos, por orden

1. **Que la PSRAM frene más de lo estimado.** QEMU no lo ve. Lo mide el benchmark.
2. **USB con hub.** Puede obligar a cambiar de pila USB o de conexión.
3. **Cantidad de arte.** 200 sectores sin repetición es el trabajo más grande del
   proyecto. Necesita un generador en el PC, no modelado a mano.
4. **Memoria interna.** USB, audio y dibujo compiten por unos 150 KB.
