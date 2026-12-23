# 10 · Criminalidad, policía y persecuciones

| Etiqueta | Significado |
|---|---|
| **Simulación** | Jugado en el simulador de PC, con pruebas repetibles |
| **Estimación** | Calculado con el código máquina del P4 en QEMU, ±30 % |
| **Compilado** | Compila para el ESP32-P4; no se ha ejecutado en la placa |

**Nada de esto se ha probado todavía en la placa.** La lista de lo que hay que probar
está [al final](#pruebas-físicas-pendientes).

![Uniformes, robo de un coche, cerco y esposas](img/criminalidad.png)

## Antes de probarlo en la placa

Hay modelos, sonidos y música nuevos: el contenido pasa a la **versión 2**.

1. `python tools/preparar_usb.py` otra vez. Las partidas se conservan.
2. `python tools/grabar.py`. Firmware y contenido van juntos: con uno viejo y otro
   nuevo, el launcher avisa y pide reinstalar.

Los ajustes guardados en la placa (modo hub incluido) se convierten solos.

## Cómo se juega

| Acción | Tecla |
|---|---|
| Golpear; disparar si llevas pulsor | Ratón izquierdo |
| Cubrirse; apuntar | Ratón derecho |
| Robar un coche ocupado, y forcejear | F junto al coche |
| Recoger equipo · Rendirse | E |

Todo se cambia en *Controles*. Se empieza sin equipo, solo con los puños.

## Reglas

**Infracción → alguien la ve → estrellas → patrullas.** La policía nunca persigue
porque sí: solo se entera si un agente lo ve, o si un testigo termina de llamar. Tumbar
al testigo o que nadie lo vea deja la infracción sin consecuencias.

| Estrellas | Respuesta | Sin ser visto, baja una en |
|---|---|---|
| 1 | Una patrulla vigila y se acerca a hablar | 14 s |
| 2 | Dos: persiguen e intentan detener | 18 s |
| 3 | Tres: cierran el paso; bastones y pulsores | 22 s |
| 4 | Cuatro, con unidades especiales y controles de carretera | 26 s |
| 5 | Cinco y hasta ocho agentes a pie | 30 s |

- Pesan la gravedad, repetir lo mismo (menos), huir a lo loco o plantar cara (más) y el
  barrio: en el monte tardan más en acudir. Fuera de la zona que registran, se enfría antes.
- Agredir a un agente son dos estrellas de golpe; derribarlo, tres, y piden refuerzos.
- Corriendo se escapa de los agentes a pie. Esconderse en un local también sirve, si no te
  ven entrar.
- **Detención:** manos arriba, un agente se coloca detrás, esposas, comisaría y resultado.
  Cuesta seis horas, el equipo y la misión en curso.
- **Dinero:** atropellar, tumbar o ser detenido ni da ni quita. Se ha eliminado la multa de
  60 $ por atropello que había antes. El hospital sigue costando 80 $.
- Nadie muere: quien cae queda aturdido unos 15 segundos y se levanta.
- El equipo (bastón de luz, pulsor, ráfaga) es de fantasía: bolas de luz lentas que se
  pueden esquivar.
- Con estrellas no se puede guardar, coger taxi ni autobús.

## Reacciones

| Quién | Qué puede hacer |
|---|---|
| Vecinos | Huir, mirar desde lejos, agacharse, refugiarse en un local, llamar, o devolver el golpe |
| Conductor al que roban | Resistirse, marcharse con el coche, dejarlo, asustarse, enfadarse o pedir ayuda |
| Resto de conductores | Frenar, acelerar, cambiar de calle, apartarse de una sirena |
| Pandilla del polígono | No quiere visitas: avisa, y después ataca |

Cada persona tiene un carácter fijo. A veces dos vecinos se pelean solos, y un agente que
pasea puede ir a separarlos; al jugador no lo buscan por eso.

## Cómo está hecho

| Archivo | Contenido |
|---|---|
| `game/crime/wanted.*` | Estrellas. Lógica pura |
| `game/crime/police.*` | Patrullas y agentes |
| `game/crime/crime.*` | Infracciones, testigos, peleas, robos, detención |
| `game/crime/fx.*` | Chispas y proyectiles, en tablas fijas |
| `game/crime_ui.cpp` | Estrellas, avisos y pantalla de comisaría |
| `tools/crime_models.h`, `ampliar_comun.cpp` | Modelos nuevos |

- **Se reutiliza lo que había.** Las patrullas van por el carril con el tráfico y, al llegar,
  pasan a la física normal con los mismos mandos que el jugador. Los agentes son peatones.
- Las patrullas salen del último sitio **conocido**, no de donde esté el jugador.
- Cada patrulla decide cinco veces por segundo, por turnos; se mira la vista de un agente
  por imagen.
- Los agentes y las patrullas ocupan el sitio de vecinos y coches normales: el total no crece.
- `mundo.gp4` no cambia ni un byte: lo nuevo se añade al final de `comun.gp4`.

## Resultados

`build/sim/prueba_crimen CARPETA_USB` juega los escenarios. En cada paso vigila además que
nadie salte de sitio, que ningún coche ni agente aparezca o desaparezca a la vista, y que no
haya números inválidos.

| Escenario del encargo | Resultado (**simulación**) |
|---|---|
| 1. Explorar sin infracciones | 225 s cerca de agentes: ninguna persecución |
| 2. Infracción | Una estrella cuando el testigo termina de llamar; sin testigos, nada |
| 3. Vecinos que observan | Cinco reacciones distintas; hasta siete comportamientos a la vez |
| 4. La policía detecta al jugador | Primer contacto a los 7 s de mediana en nueve sitios |
| 5. Robo con conductor | Los seis caracteres comprobados |
| 6. Peleas entre otros | Vecinos entre sí, y pandilla contra policía |
| 7. Detención | A pie, rindiéndose y sacado del coche en cinco sitios |
| 8. Escapar | De cuatro a cero, de una en una |
| 9. Con tráfico normal | El tráfico sigue; ningún coche montado en otro |
| 10. Memoria | Sin reservas nuevas durante el juego; ASan, UBSan y ThreadSanitizer sin avisos |

La historia completa y los seis trabajos se siguen pudiendo terminar, con el mismo dinero
final que antes (6600 $).

**Límite visto:** en un barrio de las afueras la patrulla tardó más de 60 segundos. Un aviso
allí puede caducar antes de que llegue nadie.

### Rendimiento (**estimación**)

| Escena | Total | Lógica |
|---|---:|---:|
| En coche, calma | 25,2 ms | 3,1 ms |
| En coche, cinco estrellas | 32,1 ms | 3,6 ms |
| Ese mismo sitio, sin policía | 34,4 ms | 3,8 ms |
| A pie, calma | 23,0 ms | 3,2 ms |
| A pie, cinco estrellas | 23,0 ms | 3,3 ms |

Lo que más cuesta es el sitio, no la policía; la lógica sube unos 0,5 ms. Pero en ese cruce
el tiempo ronda el límite de 33,3 ms, **con y sin policía**, y la placa ya perdía imágenes
al conducir ([09](09_usb_hub.md)). Datos: [`data/crimen_qemu.txt`](data/crimen_qemu.txt).

### Memoria

| Memoria | Cambio | De dónde sale |
|---|---:|---|
| Interna, fija | −496 bytes | Mapa del enlazador: la tabla de sonidos pasa a la PSRAM |
| PSRAM | +0,3 MB | Contado en el simulador |
| Unidad USB | +1 MB | Paquete |

## Pruebas físicas pendientes

Con la placa en el PC, `python tools/placa.py prueba --minutos 10` incluye ya cinco minutos
con cinco estrellas. Deja `persecucion.csv` y `31_persecucion.png` en `pruebas_placa/`.

| Prueba | Bien si |
|---|---|
| Persecución de cinco estrellas | Pocas imágenes tardías más que conduciendo en calma, sin reinicios |
| Memoria interna mínima | No baja respecto al recorrido en calma |
| Sirenas, golpes y música a la vez | Sin chasquidos ni cortes |
| Botones del ratón en modo hub | Golpea y se cubre |
| Luces de sirena de noche | Sin parpadeos raros en el panel |
| Detención | Se ven las esposas y la pantalla de comisaría |

Una persecución a mano: `python tools/placa.py orden "buscado 5"`. Con `buscado 0` termina.
