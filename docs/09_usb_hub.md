# USB con concentrador: qué funciona en la placa

Pruebas del 22-12-2026 en la placa real (ESP32-P4 v1.0, ESP-IDF 5.5.5), con un
adaptador de 3 puertos con interruptores en el conector rápido.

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
- El modo se cambia en *Prueba de la placa → Modo*, o con
  `python tools/placa.py orden "modo_usb 1"`. Grabar el firmware lo devuelve a directo.
