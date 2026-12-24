# NEON REQUIEM

Juego de supervivencia cyberpunk para un jugador, sin conexión, instalable en SunPlay OS desde una memoria
USB. Vive en `sunplay/apps/neon-requiem/` y no comparte código con GTA Retro P4 salvo el motor `core/`.

**Estado:** completo y probado en simulación. **Nada de lo que sigue se ha comprobado en la placa.** Los
30 fotogramas por segundo son un objetivo con una estimación detrás, no una medida.

![Capturas del simulador, a la resolución real de 320×180](img/neon_requiem.png)

## Jugar

1. Copia `sunplay/bin/neon-requiem-1.1.1.spg` (3,3 MB) a una memoria USB en FAT32.
2. Conéctala, elige *Instalar o agregar juego* y después *Jugar*.

Si tienes otra versión en el almacenamiento interno, desinstálala antes: las dos no caben juntas. Las partidas se
conservan. Una partida a medias de la 1.0.0 no se puede retomar; créditos, armas y campaña, sí.

Cabe también en el almacenamiento interno. Pide teclado y ratón. No hace falta volver a grabar SunPlay OS.

| Tecla | A pie | En vehículo |
|---|---|---|
| W A S D | Moverse | Conducir |
| Ratón | Cámara | Cámara |
| Botón izquierdo · derecho | Disparar · Apuntar | — |
| Mayús · C · Espacio | Correr · Agacharse · Saltar | — · — · Freno de mano |
| R · 1 2 3 o rueda | Recargar · Cambiar de arma | — |
| E · F | Usar o recoger · Subir | — · Bajar |
| Tab · M | Inventario · Mapa | Igual |
| H · G · Q | Curarse · Orden al escuadrón · Cambiar de hombro | — |
| B · L | — | Bocina · Luces o sirena |
| Esc · F3 | Pausa · Medidor | Igual |

Todo se cambia en *SETTINGS → Controles*, con sensibilidad, ejes y alternar o mantener.

## Qué hay

- **Ciudad** de 2 × 2 km con seis distritos: 1288 edificios sin repetir, 59 km de calles, río, viaducto,
  túnel, montaña, 111 interiores y 750 aparcamientos.
- **Hasta 900 combatientes** con nombre, aspecto, carácter, memoria e inventario propios. No hay civiles:
  todos pertenecen a una de seis facciones en guerra, van armados y buscan pelea. Solo saben lo que ven,
  oyen o les cuentan.
- **27 armas** con silueta, sonido, cargador y munición propios; cuatro piezas de armadura en cinco niveles.
- **10 vehículos** con tráfico, pasajeros y avería progresiva: humo, chispas, fuego y explosión.
- **Cinco modos**: Last Squad Standing, Endless Survival, Tactical Operations (seis operaciones), Boss
  Protocol (se abre al completarlas) y Arena Challenge. Cinco dificultades que cambian la conducta.
- Tienda y armería solo con créditos ganados jugando, tres presets, diez operadores que solo cambian el
  aspecto, introducción y final.

![Plano de la ciudad](img/neon_mapa.png)

El plano no es una cuadrícula: el orden de sus calles es 0,06, donde 1 es una cuadrícula perfecta y 0 el
desorden total. El 42 % de los tramos son curvos.

## Qué está comprobado

| Sistema | Compilado para el P4 | En simulación | En la placa | En una partida real |
|---|---|---|---|---|
| Paquete, instalación y lanzamiento desde SunPlay OS | Sí | Sí: consola simulada, y el `.spx` real en QEMU | No | No |
| Ciudad, sectores, ocultación y niveles de detalle | Sí | Sí | No | No |
| NPC, percepción, memoria y escuadrones | Sí | Sí, con 50 a 900 | No | No |
| Facciones, tácticas y recuperación de atascos | Sí | Sí | No | No |
| Armas, armaduras, inventario y botín | Sí | Sí | No | No |
| Vehículos, colisiones y atropellos | Sí | Sí | No | No |
| Los cinco modos y las seis operaciones | Sí | Sí, terminados por un robot | No | No |
| Teclado y ratón a la vez | Sí | Sí, con eventos simulados | No | No |
| Guardado con cortes de corriente | Sí | Sí, un corte en cada paso | No | No |
| Quitar la memoria USB jugando: pausa, vuelta y guardado | Sí | Sí, en la consola simulada | No | No |
| Sonido | Sí | Mezcla comprobada; **nadie lo ha escuchado** en el ES8311 | No | No |
| Memoria USB, K400+ y ratón en un concentrador | Es de SunPlay OS | Sus pruebas siguen pasando | No con este juego | No |
| 30 fotogramas por segundo | — | Solo estimado | No | No |

Las pruebas automáticas son 194 comprobaciones en 30 grupos, casi todas pasadas también con el detector de errores de
memoria. Las de SunPlay OS y las del concentrador siguen pasando. El motor compilado para GTA Retro P4 es idéntico
byte a byte al de antes.

### Resultados que pedía el encargo

| Qué | Pedido | Medido en simulación |
|---|---|---|
| Disparos que fallan los NPC | 26–40 % | 28 % (Nightmare) a 37 % (Operative); 33 % de media |
| De la avería a la explosión | 9–14 s | 9,0 a 13,9 s en 60 vehículos |
| NPC contra el mismo objetivo | No todos contra el jugador | 8 como mucho |
| Funcionamiento largo | Estable | 20 minutos sin estados imposibles ni memoria nueva |

## Qué cambia en la 1.1.0

| Qué fallaba en la 1.0.0 | Causa | Medido antes | Medido ahora |
|---|---|---|---|
| Vehículos transparentes | Los laterales de la carrocería, los cristales y el carenado de la moto tenían los triángulos al revés, y el motor no dibuja las caras de espaldas | Se veía a través del 26–41 % (camión, 14 %) | 0–2,2 % |
| Gente neutral | Más de la mitad de la población eran civiles; en cuatro de los cinco modos, todos | 440 a 800 neutrales, 431 a 766 sin arma | 0 y 0 |
| NPC pasivos | Los civiles se escondían o charlaban, y todos los combatientes seguían el mismo guion | 20 % del tiempo parados | 1 % |
| NPC uno encima de otro | Solo se apartaban andando, nunca al quedarse quietos | 82 parejas en 3 minutos | 0 |
| Pies que resbalan | La zancada no se correspondía con la velocidad | 24–51 % en línea recta | 10–18 % en línea recta, 26 % en pleno combate |
| Coches dentro de paredes | Solo tres círculos por coche: las esquinas no chocaban | 0,94 m | 0,14 m |
| Coches uno dentro de otro | Círculos en vez de cajas | 0,34 m | 0 |
| Ruedas en las cuestas | La carrocería se inclinaba y las ruedas no | — | Siguen el suelo |

**La guerra.** Libres, Praxis, Hijos del Neón, Acero-09, Cresta Negra y Guardia de Vidrio. Cada una tiene
distrito, armas, colores y vehículos. En Last Squad Standing, además, los que compiten son enemigos de todos.
Las tropas caídas se relevan con otras de la facción que va perdiendo; los que compiten, no.

**Las decisiones.** Cada NPC puntúa nueve tácticas (avanzar, moverse de lado, retroceder, cubrirse, flanquear,
buscar posición, apoyar, aguantar y replegarse) según su carácter, su vida, su munición, la distancia y lo que
ya hacen los suyos. Reserva su puesto, así que nadie más va al mismo. En las pruebas, el impulsivo avanza el
39 % del tiempo y el desconfiado, el 9 %; heridos se protegen el doble.

**Los atascos.** Se mide lo que avanza de verdad. Si no avanza: rodea, cambia de lado, da la calle por cortada
y avisa a los demás; solo si nadie lo ve, vuelve a la acera. Con un edificio en medio llegan 39 de 40; con la
calle cortada por coches, 11 de 11.

**Los atropellos.** Empujan y aturden entre uno y dos segundos, sin quitar vida, y después hay tres segundos
de inmunidad. A los compañeros solo los apartan.

**La dureza.** Con todos en guerra, el primer contacto llega antes: quien se queda quieto aguanta entre uno
y dos minutos y medio; antes, más de cuatro. Hay un límite de enemigos a la vez contra ti (1, 2, 3, 5 u 8
según el nivel).

## Qué cambia en la 1.1.1

**El tirón con poca vida.** Con menos de 28 de vida se teñía de rojo la pantalla entera, píxel a píxel, y eso
costaba 5 ms por imagen. El juego va al compás de la pantalla: la imagen que pasa de 33,3 ms espera a la
siguiente vuelta y dura 50. Por eso iba bien sano, se trababa herido y se soltaba al morir. Ahora laten en rojo
solo los bordes, y cuesta 0,6 ms.

**Los tiroteos y Red District.** El tiempo no se iba en la IA ni en los disparos:

| Qué sobraba | Qué se ha hecho |
|---|---|
| Pegado a un edificio, ese edificio dejaba de tapar y se dibujaban hasta 100 que no se ven | Su silueta se recorta por delante de la cámara y tapa edificios, objetos, personas y suelo |
| El pavimento iba en grupos de 140 m: 12.000 vértices para 800 triángulos visibles | Grupos de unos 40 m. La ciudad es la misma, triángulo a triángulo |
| El segundo núcleo esperaba mientras se calculaba la IA | La IA se calcula a la vez que se dibuja. Lo tuyo va antes: respondes en la misma imagen |
| Un núcleo acababa el dibujo antes que el otro | El reparto se ajusta solo en cada imagen |
| Humo y halos se rellenaban como triángulos, con sus esquinas vacías | Rectángulos que solo recorren lo pintado |

De paso, las paredes de la entrada de los locales y las laterales de los garajes ya se ven desde dentro: antes
eran invisibles, aunque paraban las balas. Y los compañeros ya no tapan la cámara al pasar pegados a ella.

## Coste estimado

Código máquina del P4 ejecutado en QEMU con 800 NPC. La cuenta fija (1,7 ciclos por instrucción) puede
fallar un 30 %. El presupuesto es 33,3 ms. Las dos versiones se han medido con el mismo modelo, más estricto
que el de antes: reparte cada franja entre los dos núcleos, en vez de suponer un reparto perfecto. *Lentas* son
las imágenes que se pasan, de 240.

| Escena | 1.1.0: media · peor · lentas | 1.1.1: media · peor · lentas |
|---|---|---|
| Neo Central | 27,1 · 35,5 · 39 | 24,0 · 31,2 · 0 |
| Neo Central con lluvia | 29,8 · 33,5 · 2 | 25,9 · 30,4 · 0 |
| Red District | 29,4 · 37,8 · 14 | 27,2 · 30,5 · 0 |
| Industrial-09 | 25,7 · 31,8 · 0 | 21,4 · 26,6 · 0 |
| Crystal Heights | 24,5 · 30,5 · 0 | 21,7 · 27,8 · 0 |
| Black Mountains | 24,2 · 33,6 · 2 | 22,1 · 31,7 · 0 |
| Corporate Zone | 26,2 · 31,5 · 0 | 22,6 · 28,1 · 0 |
| En deportivo | 25,1 · 29,2 · 0 | 23,0 · 27,8 · 0 |
| Endless | 32,3 · 44,3 · 98 | 22,5 · 31,0 · 0 |
| Arena | 30,9 · 42,3 · 95 | 23,0 · 31,7 · 0 |
| Frente en Neo Central | 33,5 · 40,9 · 116 | 22,7 · 30,9 · 0 |
| Frente en Red District, con explosiones | 30,4 · 39,7 · 56 | 26,0 · 32,8 · 0 |
| Los dos frentes con 20 de vida | sin medir | 28,2 · 34,4 · 3 de 480 |
| Introducción, vista aérea | 35,8 · 46,6 · 135 | 31,3 · **40,3** · 135 |

El detalle automático, además, sube: en los tiroteos pasa de 0,55, su mínimo, a entre 0,99 y 1,12, salvo en el
frente con explosiones. Pasar de 50 a 900 NPC cuesta 2,1 ms. La introducción sigue pasándose.

| Memoria | Uso |
|---|---|
| PSRAM que pide el juego | 19,0 MB, más 0,4 de programa |
| Interna | 31 KB de programa, 25 KB de datos y 28 KB de pilas, más el bloque de dibujo del sistema |
| Texturas · Sonido | 1,5 MB · 1,7 MB |
| Flash | Nada: el programa va en PSRAM y jugando no se escribe |

## Pruebas físicas

En este orden. Si falla una, no sigas: mándame qué has visto y una foto de la tabla de la prueba 2.

Las medidas quedan también en `medicion.csv` y `rendimiento.csv`, junto a tus partidas. Por defecto están en
el almacenamiento interno: para poder copiarlas al PC, elige antes en la configuración de SunPlay OS que las
partidas se guarden en la unidad del juego e instálalo en la memoria USB.

| # | Prueba | Bien si |
|---|---|---|
| 1 | Instalar desde la memoria USB y pulsar *Jugar* | Llega al menú. **Es la clave:** ejecuta el juego desde la PSRAM, algo que aún no se ha hecho en la placa |
| 2 | *SETTINGS → Medir rendimiento* | Tabla de FPS con 50, 100, 200, 400, 700 y 900 NPC. Pon en *Población* la mayor cifra en verde |
| 3 | *SETTINGS → Probar teclado y ratón*, con varias teclas y los dos botones | Se ven todas a la vez. Anota la latencia |
| 4 | Concentrador de tres puertos con memoria, K400+ y ratón | Los tres funcionan a la vez durante diez minutos |
| 5 | Last Squad Standing con F3 | Anota los FPS en Red District y en un tiroteo |
| 6 | Escuchar disparos, motores, lluvia y música | Sin cortes ni chasquidos, y se nota de qué lado viene |
| 7 | Conducir de Neo Central al mirador de Black Mountains | Los edificios llegan a tiempo; no aparecen de golpe |
| 8 | Con el juego instalado en la memoria USB, sacarla jugando y volver a ponerla | SunPlay OS pausa y espera. Al volver, la partida sigue donde estaba y se puede guardar |
| 9 | Desenchufar el ratón y el teclado, y volver a ponerlos | Ninguna tecla se queda pulsada |
| 10 | Quitar la corriente justo al guardar | Al volver está la partida nueva o la anterior |
| 11 | Una operación entera y una partida hasta ganar o perder | Termina, paga y guarda |
| 12 | Media hora seguida, y abrir y cerrar diez veces | Sin reinicios; *RAM mínima* no baja cada vez |
| 13 | Mirar vehículos de cerca, de lejos y desde los cuatro lados | Carrocería, cristales, luces y ruedas completos; en las cuestas, las cuatro ruedas en el suelo |
| 14 | Conducir contra una pared, otro coche, un grupo enemigo y tus compañeros | No atraviesas nada. Los enemigos caen y se levantan; los compañeros solo se apartan |
| 15 | Seguir un tiroteo entre facciones sin intervenir | Se mueven, se cubren y no se amontonan. Anota los FPS con F3 |
| 16 | Dejarse herir por debajo de 28 de vida en pleno tiroteo, con F3 | Los FPS no caen; los bordes laten en rojo |

Si va justo: *Detalle* en *Bajo* y *Población* a 400.

## Cómo está hecho

| Pieza | Dónde | Idea |
|---|---|---|
| Ciudad | `herramientas/gen_ciudad.py`, `src/city.*` | Se genera en el PC y viaja como datos: 1 MB comprimida |
| Edificios | `src/architecture.*` | **Los construye la consola** al acercarse, en el segundo núcleo. No se lee nada del USB jugando |
| Escena | `src/scene.*` | 34 sectores cercanos y 26 edificios con todo el detalle; el resto, siluetas. Un horizonte por columnas descarta lo tapado |
| NPC | `src/npc.cpp` | Tres niveles por distancia sobre el mismo registro de 456 bytes. Cerca, rayos de visión y rutas; lejos, avance por la red de calles y encuentros por estadística |
| Decisiones | `src/tactics.cpp`, `src/mind.h` | Plan de escuadrón, nueve tácticas por carácter y situación, coberturas y puestos reservados |
| Combate, vehículos, modos | `src/combat.cpp`, `vehicles.cpp`, `match.cpp` | El jugador usa las mismas estructuras que los NPC. Los vehículos chocan como cajas giradas |
| Mandos | `src/input.*` | Cada evento cuenta aunque dure menos de una imagen. El ratón se relee justo antes de fijar la cámara, sin suavizado ni aceleración |
| Sonido | `src/audio.*`, `herramientas/sonido.py` | 86 efectos y 95 s de música sintetizados; 18 voces con posición |
| Guardado | `src/profile.*` | Escribe aparte, comprueba y sustituye; conserva la copia anterior |
| Consola | `puerto.cpp` | Lo único que conoce SunPlay OS |

Tres reglas que conviene no romper:

- **Las tropas lejanas «toman el metro».** Para que siempre haya frente cerca, los escuadrones sin contacto a
  más de 420 m salen por una calle cercana que no estás viendo. Son los mismos, con su memoria. Los rivales no
  lo hacen.
- **El dibujo no lee el mundo.** `World::rest()` mueve a los NPC mientras se rellenan los triángulos. Si algo del
  relleno mirase a un NPC, los dos núcleos se pisarían.
- **Las opciones de compilación cambian la carpeta de objetos.** Mezclar objetos de opciones distintas dio un
  módulo que se colgaba al arrancar.

El motor `core/` tiene añadidos dentro de `#ifdef GP4_NEON`; sin esa opción es el de siempre.

## Construir y probar

Con las herramientas de ESP-IDF 5.5, Python 3 (numpy, scipy, pillow, shapely 2.1) y g++:

```
sunplay/apps/neon-requiem/construir.sh                       # build/neon-requiem-1.1.1.spg
make -C sunplay/apps/neon-requiem/sim -j4                    # simulador y pruebas
sunplay/apps/neon-requiem/sim/probar.sh DATOS TEMPORAL       # todas las pruebas; DATOS: build/apps/neon-requiem/datos
sunplay/apps/neon-requiem/sim/spx.sh                         # el módulo real, en QEMU
sunplay/apps/neon-requiem/sim/qemu.sh DATOS SALIDA           # coste estimado
```

## Límites conocidos

- La vista aérea de la introducción baja de 30 imágenes por segundo. Los tiroteos con explosiones quedan justos.
- Uno de cada cuarenta NPC no encuentra en 45 segundos el camino alrededor de un edificio.
- Los pies aún resbalan algo al cambiar de dirección de golpe.
- La cobertura detrás de contenedores y jardineras se decide por tamaño, no por la silueta exacta.
- Los NPC hablan con texto en pantalla y sonidos cortos; no hay voces grabadas.
- Los edificios con interior tienen solo la planta baja.
- El teclado es digital: la respuesta rápida existe, la presión analógica no.
- Los revólveres hacen 7 y 9 de daño; el encargo solo fijaba 3–4 para las pistolas.

## Referencias visuales

Solo se miraron para decidir luz, color y proporciones: bordes de torre con LED, coronas de color, zócalos
comerciales y pocas ventanas encendidas en las viviendas. No hay ninguna imagen ajena en el juego ni en el
repositorio.

- [Bank of China Tower y Cheung Kong Center de noche](https://commons.wikimedia.org/wiki/File:Bank_of_China_Tower_and_Cheung_Kong_Center_in_Hong_Kong_by_night.jpg), PrzemekJaczewski, CC BY-SA 4.0
- [Hong Kong Skyline at Night](https://commons.wikimedia.org/wiki/File:Hong_Kong_Skyline_at_Night_-_panoramio.jpg), Bohao Zhao, CC BY 3.0
- [Fachada en Fa Yuen Street, Mong Kok](https://commons.wikimedia.org/wiki/File:HK_MK_%E6%97%BA%E8%A7%92_Mong_Kok_%E8%8A%B1%E5%9C%92%E8%A1%97_Fa_Yuen_Street_Hung_Wai_Building_facade_night_January_2023_Px3_01.jpg), CC BY-SA 4.0
- [Lights and color in cyberpunk environments](https://80.lv/articles/lights-and-color-in-cyberpunk-environments) y [Pixelblog 42: cyberpunk](https://www.slynyrd.com/blog/2023/1/30/pixelblog-42-cyberpunk-pixel-art), sobre paleta y contraste
