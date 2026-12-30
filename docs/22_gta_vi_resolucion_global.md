# GTA VI The Single Edition: resolución global

Fase 2 de la versión 1.6.0: un solo ajuste manda sobre todo lo que se ve, y 400 × 240 cuesta menos. La fase 1, la policía, está en
[21](21_gta_vi_policia.md). La historia, las misiones y los diálogos no se tocan.

> **Rendimiento:** los tiempos de esta página son de la 1.6.0. Los de ahora están en [23](23_gta_vi_30_fps.md).

**Nada de esto se ha probado en la placa.** Las imágenes son del simulador, y los tiempos salen de QEMU: son estimaciones.

![Una misión, el menú, el selector y el mapa a 320 × 192, 400 × 240 y 800 × 480](img/gta_vi_resolucion_global.jpg)

*De izquierda a derecha, 320 × 192, 400 × 240 y 800 × 480, tal como salen en la pantalla.*

## Cómo funciona

Hasta la 1.5.2 solo el mundo se calculaba a la resolución elegida. La letra, los menús, el mapa y los subtítulos iban siempre a 800 × 480, y
cada imagen se ampliaba en la memoria grande antes de dibujar la interfaz encima.

| Paso | Ahora |
|---|---|
| 1. El ajuste | `Settings::res`, el único. Lo lee `Renderer`, y todo lo que se dibuja pregunta ahí cuánto mide la imagen |
| 2. El mundo | Se pinta directamente a esa medida |
| 3. La interfaz | Encima, en la misma imagen: indicadores, minimapa, subtítulos, menús, mapa, carga y transiciones |
| 4. La pantalla | Al final se amplía todo junto a 800 × 480 |

- **Se conservan las siete resoluciones:** 320 × 192, 360 × 216, 400 × 240, 480 × 288, 600 × 360, 640 × 384 y 800 × 480. Todas son de 5:3, como la
  pantalla: nada se deforma ni quedan bandas.
- **400 × 240 es la de fábrica** y sale marcada como *recomendada*.
- Se cambia en *Configuración → Pantalla → Resolución*, también en plena partida. Hay un instante en negro mientras se lee la letra de esa medida.
- Se guarda al aplicarla y se recupera al encender. Los ajustes de versiones anteriores siguen valiendo.
- Cambiarla no pide memoria.

### La letra

Cada resolución tiene **su propio juego de letra, iconos y título**, dibujado a esa medida y ajustado al punto. No es la letra grande encogida: por eso
a 320 × 192 se sigue leyendo. En la memoria solo está el que se usa.

A poca resolución la letra ocupa más. Los menús, la ayuda y las tiendas se han adaptado: textos más cortos donde no cabían, puntos suspensivos en
los nombres largos y la ayuda por páginas, que se pasan con las flechas.

### Ampliar a la pantalla

| Opción | Cómo | Con qué resoluciones |
|---|---|---|
| **Por el chip**, la de fábrica | El PPA de la placa, en el mismo paso en que gira la imagen. No gasta procesador. Suaviza un poco entre punto y punto | 320 × 192, 400 × 240 y 640 × 384 |
| **Nítida** | El programa, sin suavizar. Cuesta de 3 a 4 ms por imagen a 400 × 240 | Todas las menores de 800 × 480 |

El chip amplía en pasos de 1/16. Con 360 × 216, 480 × 288 y 600 × 360 no llegaría justo a 800 × 480 y dejaría bandas: esas tres van siempre en nítida.

## Rendimiento

### Qué lo frenaba

Decías que a 400 × 240 veías unas 25 imágenes por segundo en sitios llenos. Mi estimación daba 30, así que se quedaba corta. He ajustado el modelo
con tu dato: con 2,35 ciclos por instrucción en lugar de 1,7, la 1.5.2 da 25 en las mismas zonas. Las tablas marcadas como **ajustado a tu placa** usan
ese valor. Sigue siendo un cálculo: lo confirma o lo desmiente el medidor (F3).

Reparto de una imagen de la 1.5.2 al volante por el centro, ajustado a tu placa: 39,8 ms.

| Parte | ms | ¿Es la causa? |
|---|---|---|
| Pintar el mundo y ampliarlo | 22,2 | **La mayor.** Edificios lejanos y suelo, sobre todo |
| Simulación: vecinos, tráfico, física y misiones | 6,7 | La segunda, y crece con la gente. De ella, los vecinos son unos 2 ms y el tráfico, 1; la física no llega a medio |
| Geometría | 5,4 | Crece con lo que se ve |
| Interfaz y lo que se hace a la vez | 3,6 | Se dibujaba siempre a 800 × 480 |
| Preparar | 1,9 | No |
| Sonido, en su propia tarea | 2,9 | **Escondida:** le quitaba tiempo al segundo núcleo y mi estimación no la sumaba |
| Memoria PSRAM | — | Contribuye: unas 6.000 esperas por imagen eran solo de escribirla ampliada |

### Qué se ha hecho

| Cambio | Efecto estimado |
|---|---|
| Pintar a la medida elegida y ampliar al final, por el chip | Entre 1 y 3 ms, y la cuarta parte de escrituras de imagen en la PSRAM |
| Mezcla de sonido reescrita | De 2,9 a 1,4 ms por imagen. Suena igual, muestra a muestra |
| Luz de la ciudad repartida entre los dos núcleos | Alrededor de 1 ms |
| Vecinos: descartar antes lo que no les afecta | Unas décimas |
| Halos de luz de dos en dos puntos | Unas décimas con sirenas cerca |

Y **solo cuando ni con el detalle al mínimo se llega a 30**:

- La bruma puede acercarse algo más: hasta el 57 % de la distancia de dibujo elegida, en lugar del 66 %.
- Los vecinos tranquilos que quedan fuera de la vista avanzan una imagen de cada dos.
- En un corro pegado a la cámara, solo tú y uno más lleváis el modelo grande.

No hay menos gente, menos tráfico ni menos policía.

### 400 × 240, ajustado a tu placa

| Escena, ms: media · peor imagen | 1.5.2 | 1.6.0 | Imágenes por segundo |
|---|---|---|---|
| **Con mucha gente o tráfico** | | | |
| Al volante por el centro | 39,8 · 43,3 | 35,2 · 38,7 | 25,1 → 28,4 |
| Ciudad residencial | 38,9 · 43,2 | 34,0 · 37,3 | 25,7 → 29,4 |
| Al volante, autopista | 38,4 · 41,7 | 34,1 · 37,2 | 26,0 → 29,3 |
| Tráfico intenso | 38,2 · 41,7 | 33,8 · 37,7 | 26,2 → 29,6 |
| Paseo de la playa, multitud | 33,6 · 35,5 | 30,4 · 32,6 | 29,8 → 30,0 |
| **Con poca** | | | |
| Sierra, mirador | 30,9 · 33,3 | 27,6 · 30,6 | 30,0 → 30,0 |
| Playa | 28,4 · 30,8 | 25,9 · 28,4 | 30,0 → 30,0 |
| Suburbio | 27,7 · 30,4 | 24,8 · 28,5 | 30,0 → 30,0 |
| Centro | 27,3 · 29,2 | 24,7 · 26,1 | 30,0 → 30,0 |
| Industrial | 27,0 · 29,0 | 24,0 · 26,2 | 30,0 → 30,0 |
| Centro, noche y lluvia | 26,4 · 27,9 | 23,8 · 25,7 | 30,0 → 30,0 |
| Financiero, de noche | 25,3 · 27,4 | 22,9 · 25,1 | 30,0 → 30,0 |

**Los 30 estables no están garantizados en las cuatro zonas más llenas:** se quedan entre 28,4 y 29,6. La tabla no suma el ahorro del sonido ni el de la
memoria, así que podría ser algo mejor. Si quieres 30 seguros, 320 × 192 los da en las 12 escenas.

### Las siete resoluciones

Media de 12 escenas. *Llenas*: ciudad residencial, volante por el centro, multitud y tráfico intenso. El presupuesto para 30 es de 33,3 ms.

| Resolución | 1.5.2 → 1.6.0, ms de media | Ajustado a tu placa: ms de media · peor imagen | Imágenes por segundo, media | En las llenas | Escenas a 30 |
|---|---|---|---|---|---|
| 320 × 192 | 22,4 → 18,9 | 24,3 · 32,1 | 29,3 → **30,0** | 28,5 → **30,0** | 8 → **12** de 12 |
| 360 × 216, nítida | 24,4 → 24,2 | 31,4 · 41,4 | 28,4 → 28,8 | 26,3 → 27,4 | 7 → 8 de 12 |
| **400 × 240** | 24,1 → 22,0 | 28,4 · 38,7 | 28,6 → **29,7** | 26,7 → **29,4** | 7 → 8 de 12 |
| 400 × 240, nítida | 24,1 → 24,8 | 32,5 · 43,2 | 28,6 → 28,5 | 26,7 → 26,7 | 7 → 7 de 12 |
| 480 × 288, nítida | 30,8 → 30,7 | 41,7 · 55,2 | 24,5 → 24,6 | 20,3 → 20,7 | 0 → 0 de 12 |
| 600 × 360, nítida | 39,0 → 39,2 | 54,2 · 70,6 | 19,0 → 18,8 | 16,1 → 16,2 | 0 → 0 de 12 |
| 640 × 384 | 41,9 → 34,1 | 47,0 · 63,2 | 17,7 → 21,8 | 15,1 → 18,5 | 0 → 0 de 12 |
| 800 × 480 | 36,0 → 35,2 | 48,5 · 69,5 | 21,0 → 21,4 | 16,7 → 17,2 | 0 → 0 de 12 |

- La primera columna usa el modelo de siempre, 1,7 ciclos por instrucción, para poder comparar con [20](20_gta_vi_lejos_y_resolucion.md).
- **800 × 480 frente a 400 × 240:** casi el doble de tiempo en sitios llenos, 58 ms frente a 33. La diferencia es pintar.
- 600 × 360 sigue sin compensar: tarda más que 640 × 384, que la amplía el chip.

### Con la policía detrás

A 400 × 240, cinco estrellas, 25 segundos de persecución con patrullas y helicópteros. Ajustado a tu placa:

| Escena, ms: media · peor | 1.5.2 | 1.6.0 | Imágenes por segundo |
|---|---|---|---|
| A pie, en el paseo de la playa | 40,8 · 46,6 | 37,4 · 44,6 | 24,5 → 26,7 |
| A pie, de noche en el centro | 25,3 · 29,4 | 24,2 · 27,8 | 30,0 → 30,0 |
| Al volante por el centro | 52,4 · 58,9 | 47,2 · 55,0 | 19,1 → 21,2 |

Es lo más pesado del juego y **no llega a 30**, aunque ahora hay más policía que antes y cuesta menos. Las partidas no son idénticas en las dos
versiones: vale como orden de magnitud.

### Con el modelo de cachés

Simula las memorias del chip y cuenta cada espera a la PSRAM. Da el mejor caso, el medio y el peor, según lo rápida que sea esa memoria.

| A 400 × 240, ms | 1.5.2 | 1.6.0 |
|---|---|---|
| Ciudad residencial | 22,3 · 25,8 · 31,0 | 20,4 · 23,3 · 27,7 |
| Al volante por el centro | 22,5 · 26,0 · 31,2 | 20,2 · 23,1 · 27,4 |
| Paseo de la playa, multitud | 20,6 · 23,8 · 28,5 | 19,4 · 22,1 · 26,2 |

### Probado y descartado

| Idea | Por qué no |
|---|---|
| Suelo sin comparar la profundidad, como a 800 × 480 | A 400 × 240 los tramos son cortos: sale 0,7 ms peor |
| Bajar más el detalle automático | No ahorra nada: ya no queda qué simplificar |
| Calcular una imagen mientras se pinta la anterior | Unos 3 ms, a cambio de una imagen de retraso en los mandos |

## Memoria

| Memoria | 1.5.2 | 1.6.0 |
|---|---|---|
| PSRAM del juego | 20.759 KB | 20.765 KB |
| Programa, en PSRAM | 1.252 KB | 1.303 KB |
| **PSRAM en total**, de 22.100 pedidos | 22.011 KB | 22.068 KB |
| Interna del módulo | 57 KB | 56 KB |
| Interna, datos y bloque de dibujo | 251 KB | 251 KB |
| Letra e iconos en memoria | 351 KB | 275 KB como mucho, según la resolución |
| Letra e iconos en la memoria USB | 0,35 MB | 1,17 MB |
| Paquete | 91,9 MB | 92,2 MB |

Sobran 32 KB de lo que pide el manifiesto. Es poco: lo próximo que se añada tendrá que hacer sitio antes.

## Pruebas

| Prueba | Resultado |
|---|---|
| Mundo, letra, indicadores y mapa a la misma medida, en las siete, por el chip y nítida | Bien |
| Textos que se salen o se pisan: 63 pantallas en las siete resoluciones, 17.644 textos | 0 |
| Subtítulos, también dos a la vez y de tres renglones | Bien, tras corregir un fallo |
| Menú principal, pausa, mochila, mapa, configuración, tiendas, ayuda, teléfono e indicadores de misión | Bien |
| 160 cambios seguidos en plena partida | Bien: sin restos, sin mezclar medidas y sin pedir memoria |
| Apagar y encender | Vuelve la resolución guardada, con su letra |
| Ajustes y partidas de la 1.5.2 abiertos con la 1.6.0 | Bien: dinero, misiones, sitio, hora y resolución |
| Cambios de resolución con las cuatro tareas a la vez, con detector de carreras | 0 carreras |
| Accesos de memoria inválidos (`SAN=1`) | 0 |
| Mezcla de sonido, contra la anterior | 1.102.500 muestras iguales |
| Halos, contra la referencia | Iguales punto a punto |
| Las 20 pruebas del juego y las 8 de la policía | Bien, y otra vez con el ahorro forzado las que lo usan |
| El módulo de verdad, cargado por SunPlay OS en QEMU | Bien: arranca, juega, guarda y sale |
| Instalar la 1.6.0 sobre la 1.5.2 | Bien, archivo a archivo |
| GTA Retro P4 y NEON REQUIEM | Idénticos byte a byte |
| Campaña entera jugada por el robot, 28 veces | Termina 18. Con la fase 1, 19; con la 1.5.2, 20 |

**La campaña.** Las diez que no acaban: tres detenciones en la última misión, seis en las que el robot da vueltas o se queda en un atasco, y una en la
que solo falta una grabación, «Está bien. Me rindo.», que ya faltaba en la 1.5.2. No he encontrado ningún paso que impida seguir, pero son dos menos que
antes: si una misión se te resiste, dímelo.

**Fallos encontrados y corregidos:** la letra de la resolución anterior podía durar un segundo tras dos cambios seguidos; una frase larga a poca
resolución se montaba sobre el subtítulo de radio; y los halos muy brillantes tiraban a rosa.

**Sin repetir:** el recorrido con la interfaz de SunPlay OS necesita LVGL y aquí no está. La interfaz del sistema no ha cambiado.

## En la placa, en este orden

1. *Configuración → Pantalla → Resolución*: prueba las siete. Pantalla llena, sin bandas, y todo el texto a la misma medida que el mundo.
2. A 400 × 240, compara *Por el chip* y *Nítida*, y quédate con la que mejor se vea. La del chip es más rápida.
3. Con el medidor en *Detallado* (F3), apunta imágenes por segundo a 400 × 240 en la ciudad residencial, al volante por el centro y en el paseo de la
   playa. **Es lo que más falta me hace:** dice si el ajuste del modelo es bueno.
4. Lo mismo a 320 × 192 y a 800 × 480.
5. Cambia de resolución en plena partida, varias veces seguidas. Luego apaga y enciende: tiene que seguir la última.
6. Escucha la radio, un motor y una conversación a la vez: sin cortes.
7. Cinco estrellas en el centro, a pie y en coche: apunta las imágenes por segundo.

## Lo que no es como se pidió

| Pedido | Qué hay |
|---|---|
| 30 estables a 400 × 240 en zonas llenas | Entre 28,4 y 30 estimados, según la zona. Con cinco estrellas, entre 21 y 30 |
| Ampliar siempre con el chip | En tres de las seis que lo necesitan. En las otras dejaría bandas |
| FPS medidos | No: la placa no está conectada. Todo es estimación |
| Lo que tarda el chip en ampliar y girar | Solo se puede medir en la placa |

## Archivos

| Archivo | Qué hace |
|---|---|
| `game/render` | La resolución: el único sitio donde se decide, y cómo se lleva a la pantalla |
| `core/include/gp4/gfx.h` · `core/src/gfx.cpp` · `motor/relleno.cpp` | Pintar a esa medida, ampliar al final y los halos |
| `game/ui/art` · `game/ui/ui.cpp` · `herramientas/interfaz.py` | La letra y los iconos de cada resolución |
| `game/game` · `game/screens.cpp` · `game/hud.cpp` | Cambio en plena partida, selector, menús y minimapa |
| `game/npc/dialogo.cpp` | Dos subtítulos sin pisarse |
| `game/audio` | La mezcla de sonido |
| `game/session` · `game/npc/crowd` · `game/world/collision.cpp` · `game/world/view.h` | El ahorro en la simulación |
| `puerto.cpp` | Ampliar con los dos núcleos y elegir lo que recibe el chip |
| `sim/prueba_resolucion.cpp` · `prueba_hilos.cpp` · `consola.h` · `sim/qemu` | Pruebas y medidas. `LENTO=235`: el modelo ajustado a tu placa |
