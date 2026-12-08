# Relay nativo experimental

Se recuperó la conexión de un relay SourceTV en Linux x86 con L4D2 2.2.4.3,
build `10097`. Una variante del Valve Server Plugin (VSP) habilitó el socket
UDP de cliente en memoria durante el arranque. La prueba de control quedó en
`0 CL`. Con la variante, el relay abrió el socket, completó la conexión al
maestro y aceptó espectadores en su propio puerto. El SHA-256 de
`engine_srv.so` coincidió antes y después de la prueba.

El VSP publicado prepara las cvars del motor. La variante de relay y la
variante con búfer de salida son prototipos ajustados al build probado.

## Maestro y relay

- El servidor de la partida actúa como maestro al activar SourceTV y cargar
  un mapa. En la prueba del operador, `tv_enable 1` en `autoexec.cfg` bastó
  para activar la emisión.
- El relay arranca sin mapa, habilita su socket de cliente y usa
  `tv_relay <dirección>:<puerto SourceTV del maestro>`. Los espectadores
  usan el puerto SourceTV del relay. `tv_status` muestra el rol y el mapa,
  y `tv_clients` muestra las conexiones.

## Retraso observado

| Escenario | Resultado |
| --- | --- |
| Maestro sin retraso y relay nativo | El relay recibió el último marcador de un capítulo y el primero del siguiente al resincronizar. |
| Maestro con 30 s y `tv_delaymapchange 0` | La partida avanzó al siguiente capítulo. El relay perdió el último marcador del capítulo anterior y recibió el primero del nuevo. |
| Maestro con 15 s y `tv_delay 30` en el relay nativo | El relay siguió emitiendo la señal que recibía con unos 15 s de retraso. |
| Maestro sin retraso y búfer experimental en el relay | El relay emitió cuadros 900 ticks por detrás de la entrada a 30 ticks por segundo. Se comprobó la recepción de la transmisión en un cliente espectador. |
| Prueba manual con 10 s | El operador observó que el retraso funcionó bien y que el corte al cambiar de capítulo fue pequeño. La observación fue cualitativa. |

El búfer experimental de la prueba instrumentada se fijó en 30 s y mantiene
el retraso durante el capítulo activo. La prueba de 10 s es una observación
de uso separada.

## Cambio de capítulo y demos

Al recibir el capítulo siguiente, el relay reinicia su estado y vuelve a
llenar el búfer. Los cuadros pendientes del capítulo anterior se pierden
en la emisión. Para conservarlos en vivo, la salida tendría que terminar
de reproducir el capítulo anterior mientras la entrada ya recibe el nuevo.
Durante una prueba de transición también se observó un reinicio del relay.

Una demo de prueba del relay se cerró con una duración declarada de 122,1 s
y cero paquetes de partida después de los datos de inicio. Comprueba los
paquetes y la reproducción antes de dar una demo por válida. Para conservar
la partida, usa las demos del maestro y valida cada segmento reproducible.

En una prueba aparte, subir `tv_delay` de 10 a 15 con el relay conectado
provocó una desconexión con el motivo `Client delta ticks out of order.`.
Para repetir una medición, fija el retraso antes de conectar a los espectadores.

[Volver al funcionamiento de SourceTV](../README.md).
