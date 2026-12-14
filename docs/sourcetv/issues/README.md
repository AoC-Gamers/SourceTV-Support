# Informes de fallos de SourceTV-Support

Cada informe está en inglés y sigue el formato del informe del fogonazo. Incluye los pasos de reproducción, el resultado observado y esperado, la causa, la corrección o mitigación y el ambiente de pruebas. Los números enlazan al repositorio original.

## Correcciones versionadas

| Informe | Evidencia |
| --- | --- |
| [SourceTV inactivo en el primer mapa](first-map-cvars.md) | Arranque y conexión en el primer mapa en DEV. Prueba del VSP en Linux x86. |
| [La conexión directa a SourceTV queda sujeta al lobby](direct-connection-lobby.md) | Conexión directa en DEV. Comparación con la restricción de lobby pendiente. |
| [CRC vacío en el inicio de sesión de SourceTV](empty-string-table-crc.md) | Conexión en DEV e historial de la corrección. Captura específica del CRC pendiente. |
| [Colisión del puerto de consulta de Steam con el de SourceTV](steam-query-port.md) | Prueba nativa de selección de puerto. Comparación autenticada pendiente. |
| [Caída al desconectar un espectador de SourceTV](steam-spectator-disconnect.md) | Historial del fallo y reconexión normal en DEV. Ruta original de autenticación pendiente. |
| [Steam pierde la sesión del juego al detener SourceTV](steam-logoff-on-tv-stop.md) | Carga local con SteamWorks. Prueba autenticada de `tv_stop` pendiente. |
| [El espectador genera un evento `player_full_connect`](spectator-full-connect-event.md) | Filtro implementado. Comparación de eventos pendiente. |
| [El bot de SourceTV cuenta como jugador o votante](bot-slots-and-votes.md) | Conteo de jugadores observado en DEV. Comparación de quórum pendiente. |
| [Se acumulan fotogramas durante la hibernación](hibernation-frame-retention.md) | Poda y límites en pruebas nativas. Medición prolongada de memoria pendiente. |
| [`CUtlRBTree overflow` al cambiar de mapa](snapshot-tree-overflow.md) | Cambios normales comprobados. Caso de carga del [issue #37](https://github.com/shqke/sourcetvsupport/issues/37) pendiente. |
| [Las demos tempranas de `tv_autorecord` fallan al reproducirse](early-autorecord-demo.md) | Reproducción normal comprobada. Caso temprano del [issue #10](https://github.com/shqke/sourcetvsupport/issues/10) pendiente en el build actual. |
| [Las tablas de una demo exceden el búfer del grabador](demo-table-buffer.md) | Pruebas nativas de capacidad y serialización. Grabación real con tablas grandes pendiente. |
| [Bots invisibles con `tv_transmitall 0`](bot-visibility-pvs.md) | Prueba nativa de edicts e historial de PVS. Comparación visual pendiente. |
| [Falta el tiempo de recarga de habilidades de infectados](infected-ability-cooldown.md) | Prueba nativa de la política del [PR #50](https://github.com/shqke/sourcetvsupport/pull/50). Comparación visual pendiente. |
| [Falta el aviso de daño en el HUD](damage-hud-message.md) | Prueba nativa del mensaje del [PR #56](https://github.com/shqke/sourcetvsupport/pull/56). Comparación visual pendiente. |

## Correcciones locales probadas en DEV

| Informe | Evidencia |
| --- | --- |
| [El VSP imprime un fallo después de completar la preparación](vsp-false-load-error.md) | Arranque sin el aviso y un espectador en el primer mapa. [Issue #42](https://github.com/shqke/sourcetvsupport/issues/42) |
| [Faltan los brazos de los supervivientes en primera persona](missing-survivor-arms.md) | Pruebas con ambos elencos y selección nativa transmitida a SourceTV. [Issue #32](https://github.com/shqke/sourcetvsupport/issues/32) |
| [El fogonazo de otro jugador ilumina el arma observada](muzzle-flash-report.md) | Parche de cliente validado. Alternativa con VPK y extensión probada en un perfil aislado. |

## Mitigación versionada en develop

| Informe | Evidencia |
| --- | --- |
| [Se corta el final de la transmisión al cambiar de capítulo](chapter-transition-delay.md) | DEV confirmó la espera de los jugadores. La transición independiente de la emisión sigue pendiente. [Issue #8](https://github.com/shqke/sourcetvsupport/issues/8) |

## Fallos reproducidos en DEV

| Informe | Evidencia |
| --- | --- |
| [SourceTV conserva la cámara de pie al incapacitarse un superviviente](incapacitated-survivor-camera.md) | Altura e inclinación medidas en DEV. El camarógrafo recupera ambas en una vista compartida. La vista libre queda pendiente de un ajuste del cliente. |
| [SourceTV omite las transiciones temporales a tercera persona](temporary-third-person-camera.md) | Charger comparado en DEV, Tank probado con el director en laboratorio y monta del Jockey reportada con prueba controlada pendiente. |

## En investigación

[Tablas de SourceTV en dkr_m1_motel](vanilla-table-trace.md) · Ocho recargas en Coop DEV, cuatro con seguimiento de la limpieza de SourceTV. Sin reproducir la caída.

[Funcionamiento de SourceTV](../README.md) · [Validación en SRCDS](../../testing/README.md)
