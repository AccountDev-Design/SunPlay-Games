# USB con concentrador: qué funciona en la placa

Pruebas del 22-12-2026 en la placa real (ESP32-P4 v1.0, ESP-IDF 5.5.5), con un
adaptador de 3 puertos con interruptores en el conector rápido.

## Actualización del 23-12-2026: el modo se elige solo

**Síntoma:** con el adaptador de 3 puertos la memoria funciona y el teclado y el ratón no,
ni siquiera solos. Con un adaptador simple, todo funciona.

**Causa:** la número 1 de abajo. La placa estaba trabajando en modo directo, donde la pila
de Espressif rechaza cualquier teclado o ratón que cuelgue de un concentrador de
480 Mbit/s. El modo hub lo resuelve, pero había que activarlo a mano y nada lo avisaba.

| Cambio | Estado |
|---|---|
| Al ver un mando rechazado, la placa avisa, guarda el modo hub y se reinicia. En partida, pregunta antes | Simulado y compilado |
| Con la memoria conectada sin concentrador, el launcher vuelve al modo directo, el rápido | Simulado y compilado |
| *Prueba de la placa* enseña la velocidad de cada puerto: `USB hub: 1:12 2:12 3:1,5 4:-` | Compilado |
| Un puerto cuyo primer reinicio falla por un rebote se reintenta; antes quedaba muerto | Prueba en PC con el controlador real |
| Accionar un interruptor a destiempo podía colgar y reiniciar la placa (tres `assert`) | Prueba en PC con el controlador real |
| Si falla el reinicio del conector principal, tres reintentos (`Root port reset failed`) | Solo compilado |

**Nada de esta tabla se ha probado todavía en la placa.** Lo medido en ella está en
[Resultados](#resultados-hardware).

### Respuestas

| Pregunta | Respuesta |
|---|---|
| ¿Hace falta el protocolo Hub? | Sí, y está: la memoria funciona a través del adaptador |
| ¿Falla la enumeración? | En modo directo no llega a empezar: el puerto se rechaza por velocidad |
| ¿HID y almacenamiento a la vez? | Sí, en modo hub. Los tres detectados juntos en la placa el 22-12 |
| ¿Hay conflicto entre HID y MSC? | No: el teclado solo, sin memoria, se rechaza igual |
| ¿Es la alimentación? | No explica este síntoma: la memoria consume más y funciona. No se ha medido el consumo |
| ¿Se podría evitar el modo hub? | Haría falta un traductor de velocidad que Espressif no ofrece (comprobado en la 1.7.0, la última) |

### Comprobar en la placa

1. Graba el firmware nuevo con `python tools/grabar.py`.
2. Conecta el adaptador con los tres aparatos en el **conector rápido** y enciende.
3. Debe salir *Reiniciando en modo hub...* una vez. Después, mira *Prueba de la placa*:
   nombres del teclado y del ratón, y las teclas al pulsarlas.
4. Apaga y enciende cada interruptor, de uno en uno y deprisa. Los demás deben seguir.
5. Desenchufa el adaptador entero y vuelve a ponerlo.

Si algo falla, con el PC en el conector lento: `python tools/placa.py orden "placa"`.
Que un puerto salga con `-` significa que el adaptador no anuncia nada en él: interruptor,
cable o corriente. Un número sin nombre de teclado apunta al controlador.

Pruebas en el PC: `tests/usb_hub/probar.sh` (controlador de puertos con 20 000 cambios al
azar) y `build/sim/prueba_usb CARPETA AJUSTES` (elección del modo).

## Causas

1. **Modo directo.** El adaptador trabaja a 480 Mbit/s. Un teclado o un ratón van a
   12 o 1,5 Mbit/s y necesitan que alguien traduzca la velocidad (*Transaction
   Translator*). La pila USB de Espressif no lo hace y desactiva ese puerto
   (`firmware/components/usb/src/hub.c`, `EXT_PORT_CONNECTED`). La memoria sí va a 480
   y por eso funciona. Con un adaptador simple no hay concentrador ni traducción.
2. **Modo hub.** Es la solución prevista (todo a 12 Mbit/s), pero no arrancaba: el HAL
   de ESP-IDF 5.5.5 no ofrece la opción, y `usb_host_install` daba
   `ESP_ERR_NOT_SUPPORTED`. El firmware se quedaba parado y repetía el fallo en cada
   encendido.

## Correcciones

- `hcd_dwc.c`: activa el bit *FS/LS only* del controlador al dar corriente al puerto y
  otra vez justo antes de reiniciar el bus, que es cuando se decide la velocidad. Con
  solo lo primero, al desenchufar el adaptador entero y volver a ponerlo el
  concentrador volvía a 480 Mbit/s y se perdían teclado y ratón (visto en la placa).
- `usb.cpp`: si el modo hub fallara, se sigue en modo directo en vez de pararse.

## Resultados (hardware)

| Prueba | Resultado |
|---|---|
| Memoria, receptor Logitech 046D:C52B y ratón 1BCF:08B8 a la vez, modo hub | Detectados los tres |
| Seis reinicios seguidos con los tres | 6 de 6 con cada corrección, en 1,8 s tras contestar la placa |
| Desenchufar el adaptador entero y volver a ponerlo, en partida | Vuelven los tres sin reiniciar la placa (una vez, con la segunda corrección) |
| Quitar y poner solo el receptor Logitech | Vuelve bien (una vez, con la primera corrección) |
| Quitar y poner la memoria en partida | Pantalla de aviso y, al volver, pausa (con la primera corrección) |
| Memoria en modo directo, después del cambio | Funciona |
| Velocidad de la memoria en modo hub | 1069 KB/s; 32 KB en 30,6 ms (peor 30,9) |
| Medidor del juego en 10 sitios, modo hub | 30,2 IPS o más en todos |
| Cargar, partida nueva, guardar y abrir, modo hub | Bien; 9 s de espera al empezar |
| Conducir 2 minutos, modo hub | Sin reinicios; 859 imágenes tardías de 3613; mínimo de memoria interna 1208 bytes |
| Conducir 2 minutos, modo directo | Sin reinicios; 898 de 3598; mínimo 772 bytes |

Las dos conducciones son de la versión 41239d9, antes de reducir la memoria en cd5da93.
Con cd5da93, una partida real de unos 9 minutos en modo hub bajó hasta 2648 bytes de memoria
interna, con 1415 imágenes tardías.

Las imágenes tardías y la falta de memoria interna aparecen en los dos modos: no las
causa el concentrador, y están **sin resolver**.

## Sin probar todavía

- Que las teclas y el movimiento lleguen al juego a través del concentrador.
- Repetir muchas veces la reconexión, y los interruptores del adaptador. Con la primera
  corrección, una secuencia rápida de quitar y poner dio `Root port reset failed`.
- Consumo eléctrico. No ha habido avisos de corriente ni reinicios, pero no se ha medido.

## Límites

- En modo hub la memoria no puede pasar de 1 MB/s, aproximadamente: es el máximo de 12 Mbit/s.
- También se puede cambiar a mano en *Prueba de la placa → Modo*, o con
  `python tools/placa.py orden "modo_usb 1"`. Grabar el firmware lo devuelve a directo.
