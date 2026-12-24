# NEON REQUIEM

Juego de supervivencia cyberpunk para un jugador, sin conexión, instalable en SunPlay OS desde una memoria
USB. Vive en `sunplay/apps/neon-requiem/` y no comparte código con GTA Retro P4 salvo el motor `core/`.

**Estado:** completo y probado en simulación. **Nada de lo que sigue se ha comprobado en la placa.** Los
30 fotogramas por segundo son un objetivo con una estimación detrás, no una medida.

![Capturas del simulador, a la resolución real de 320×180](img/neon_requiem.png)

## Jugar

1. Copia `sunplay/bin/neon-requiem-1.0.0.spg` (3,2 MB) a una memoria USB en FAT32.
2. Conéctala, elige *Instalar o agregar juego* y después *Jugar*.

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
- **Hasta 900 NPC** con nombre, aspecto, carácter, memoria e inventario propios. Solo saben lo que ven,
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
| Armas, armaduras, inventario y botín | Sí | Sí | No | No |
| Vehículos y tráfico | Sí | Sí | No | No |
| Los cinco modos y las seis operaciones | Sí | Sí, terminados por un robot | No | No |
| Teclado y ratón a la vez | Sí | Sí, con eventos simulados | No | No |
| Guardado con cortes de corriente | Sí | Sí, un corte en cada paso | No | No |
| Quitar la memoria USB jugando: pausa, vuelta y guardado | Sí | Sí, en la consola simulada | No | No |
| Sonido | Sí | Mezcla comprobada; **nadie lo ha escuchado** en el ES8311 | No | No |
| Memoria USB, K400+ y ratón en un concentrador | Es de SunPlay OS | Sus pruebas siguen pasando | No con este juego | No |
| 30 fotogramas por segundo | — | Solo estimado | No | No |

Las pruebas automáticas son 122 comprobaciones en 20 grupos; 17 se han pasado también con el detector de
errores de memoria. Las de SunPlay OS y las del concentrador siguen pasando. El motor compilado para GTA Retro P4 es idéntico
byte a byte al de antes.

### Resultados que pedía el encargo

| Qué | Pedido | Medido en simulación |
|---|---|---|
| Disparos que fallan los NPC | 26–40 % | 29 % (Nightmare) a 38 % (Operative); 34 % de media |
| De la avería a la explosión | 9–14 s | 9,1 a 13,9 s en 60 vehículos |
| NPC contra el mismo objetivo | No todos contra el jugador | 6 como mucho |
| Funcionamiento largo | Estable | 20 minutos sin estados imposibles ni memoria nueva |

## Coste estimado

Código máquina del P4 ejecutado en QEMU con 800 NPC. La cuenta fija (1,7 ciclos por instrucción) puede
fallar un 30 %. El presupuesto es 33,3 ms.

| Escena | Media, ms | Peor, ms |
|---|---|---|
| Neo Central | 24,3 | 30,1 |
| Neo Central con lluvia | 25,8 | 29,1 |
| Red District | 28,8 | 32,0 |
| Industrial-09 | 22,7 | 27,8 |
| Crystal Heights | 21,3 | 26,9 |
| Black Mountains | 22,1 | 29,9 |
| Corporate Zone | 24,8 | 31,3 |
| En deportivo | 23,3 | 28,1 |
| Tiroteo, Endless | 29,5 | **37,0** |
| Tiroteo, Arena | 28,5 | **35,4** |
| Introducción, vista aérea | 31,0 | **40,3** |

En negrita, lo que se pasa: ahí puede haber tirones. La misma cuenta daba de 16 a 27 ms a GTA Retro P4. Con
el modelo de cachés las escenas pesadas quedan entre 20 y 24 ms, y entre 23 y 28 en el caso pesimista.

Pasar de 50 a 900 NPC cuesta 1,5 ms (de 22,0 a 23,5). El límite no son los NPC, es el dibujo.

| Memoria | Uso |
|---|---|
| PSRAM que pide el juego | 18,5 MB, más 0,4 de programa |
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

Si va justo: *Detalle* en *Bajo* y *Población* a 400.

## Cómo está hecho

| Pieza | Dónde | Idea |
|---|---|---|
| Ciudad | `herramientas/gen_ciudad.py`, `src/city.*` | Se genera en el PC y viaja como datos: 1 MB comprimida |
| Edificios | `src/architecture.*` | **Los construye la consola** al acercarse, en el segundo núcleo. No se lee nada del USB jugando |
| Escena | `src/scene.*` | 34 sectores cercanos y 26 edificios con todo el detalle; el resto, siluetas. Un horizonte por columnas descarta lo tapado |
| NPC | `src/npc.cpp` | Tres niveles por distancia sobre el mismo registro de 392 bytes. Cerca, rayos de visión y rutas; lejos, avance por la red de calles y encuentros por estadística |
| Combate, vehículos, modos | `src/combat.cpp`, `vehicles.cpp`, `match.cpp` | El jugador usa las mismas estructuras que los NPC |
| Mandos | `src/input.*` | Cada evento cuenta aunque dure menos de una imagen. El ratón se relee justo antes de fijar la cámara, sin suavizado ni aceleración |
| Sonido | `src/audio.*`, `herramientas/sonido.py` | 86 efectos y 95 s de música sintetizados; 18 voces con posición |
| Guardado | `src/profile.*` | Escribe aparte, comprueba y sustituye; conserva la copia anterior |
| Consola | `puerto.cpp` | Lo único que conoce SunPlay OS |

Dos reglas que conviene no romper:

- **Los vecinos lejanos «toman el metro».** Para que la calle esté viva, los que andan a más de 420 m salen
  por una calle cercana que no estás viendo. Son los mismos, con su memoria. Los rivales no lo hacen.
- **Las opciones de compilación cambian la carpeta de objetos.** Mezclar objetos de opciones distintas dio un
  módulo que se colgaba al arrancar.

El motor `core/` tiene añadidos dentro de `#ifdef GP4_NEON`; sin esa opción es el de siempre.

## Construir y probar

Con las herramientas de ESP-IDF 5.5, Python 3 (numpy, scipy, pillow, shapely 2.1) y g++:

```
sunplay/apps/neon-requiem/construir.sh                       # build/neon-requiem-1.0.0.spg
make -C sunplay/apps/neon-requiem/sim -j4                    # simulador y pruebas
sunplay/apps/neon-requiem/sim/probar.sh DATOS TEMPORAL       # todas las pruebas; DATOS: build/apps/neon-requiem/datos
sunplay/apps/neon-requiem/sim/spx.sh                         # el módulo real, en QEMU
sunplay/apps/neon-requiem/sim/qemu.sh DATOS SALIDA           # coste estimado
```

## Límites conocidos

- Los tiroteos cerrados y la vista aérea pueden bajar de 30 imágenes por segundo.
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
