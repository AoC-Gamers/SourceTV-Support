# Diagnóstico de firmas y ABI

SourceTV-Support enlaza funciones internas de L4D2 mediante
[sourcetvsupport.txt](../../../addons/sourcemod/gamedata/sourcetvsupport.txt).
Una actualización del motor o del servidor de juego puede cambiar un
símbolo, un patrón de bytes, una dirección derivada o el diseño de una clase.
La extensión resuelve sus dependencias obligatorias antes de activar los hooks.

## Mensajes en la consola

Si una firma falla al cargar, la consola imprime un mensaje como este.

```text
[STVS] sourcetvsupport.txt Signatures "CHLTVServer::AddNewFrame" [linux, engine]: configured selector did not match the binary
```

- **`Signatures` y `missing from the loaded gamedata`.** Revisa que la clave
  figure en el gamedata efectivo de la plataforma.
- **`Signatures` y `did not match the binary`.** La clave se cargó. Compara
  su símbolo Linux o su patrón Windows con el binario del build instalado.
- **`Addresses`.** Revisa tanto la firma de origen como los pasos `read` y
  `offset` de la dirección derivada.
- **`Offsets`.** Identifica un campo, una posición de tabla virtual o un
  subobjeto ausente o inválido en el gamedata.

Si fallan varias firmas directas, la consola muestra todas las que fallaron
en esa carga. El primer error también queda en el estado de la extensión
que muestra `sm exts list`. El selector exacto está en `Signatures` del
gamedata. La API de SourceMod entrega la dirección resuelta y el estado de
la búsqueda.

## Firmas activas

| Clave | Módulo | Corrección que depende de ella |
| --- | --- | --- |
| `CHLTVServer::AddNewFrame` | Engine | Retención de cuadros según el retraso y la frecuencia de snapshots. |
| `CFrameSnapshotManager::LevelChanged` | Engine | Limpieza de entidades empaquetadas al cambiar de mapa. |
| `DataTable_WriteSendTablesBuffer` | Engine | Escritura de tablas y clases de red en las demos. |
| `CBaseServer::IsExclusiveToLobbyConnections` | Engine | Entrada directa de espectadores SourceTV. |
| `CSteam3Server::NotifyClientDisconnect` | Engine | Manejo de la sesión Steam al desconectar un cliente HLTV. |
| `CBaseClient::SendFullConnectEvent` | Engine | Evita que el evento `player_connect_full` de un espectador HLTV se confunda con el de un jugador. |
| `CBaseAbility::ShouldTransmit` | Server | Visibilidad de las habilidades de infectados para espectadores. |
| `ForEachTerrorPlayer<HitAnnouncement>` | Server | Reenvío de avisos de daño a SourceTV. Linux usa el símbolo del template. Windows deriva el destino de una llamada en `CTerrorPlayer::OnPouncedOnSurvivor`. |

Si la extensión falla al resolver una firma obligatoria, se cancela la carga.

### Compatibilidad de las funciones visuales

En Linux x86, Survivor Arms y Muzzle Light se validan por separado al cargar
la extensión, sin consultar el número de compilación. Cada dirección de
`Signatures` debe coincidir con el símbolo esperado en el módulo cargado.
La extensión comprueba que el segmento sea legible y ejecutable para las
funciones, o legible y escribible para el gestor de snapshots.

Si una comprobación falla, busca el diagnóstico `[STVS]` en la consola.
Solo se omiten los comandos y la ConVar de la función afectada. La otra
función y la transmisión siguen disponibles si cumplen sus propios requisitos.

### Brazos de supervivientes en SourceTV

Las siguientes entradas se resuelven en `engine_srv.so`.

| Claves | Uso |
| --- | --- |
| `CHLTVClient::SendSnapshot`, `SV_DetermineUpdateType` | Aplican la selección dentro del envío a un espectador SourceTV. |
| `SendTable_WriteAllDeltaProps` | Envía un modelo completo cuando entra en la PVS del espectador. |
| `CFrameSnapshotManager::GetPackedEntity`, `g_FrameSnapshotManager` | Leen el paquete original al capturar el frame. |
| `SendTable_Encode`, `SendTable_CalcDelta` | Generan una copia y verifican que difiera en la propiedad de los brazos. |

Antes de instalar los tres hooks se comprueban instrucciones que usan el
argumento en `EAX` de `SV_DetermineUpdateType` y determinados campos de
`CEntityWriteInfo`, `CClientFrame`, `CFrameSnapshot` y `PackedEntity`.
Si cambia el código generado, revisa la convención de llamada y los
desplazamientos en [visual_compatibility.h](../../../extension/engine/visual_compatibility.h)
antes de actualizar los patrones. Estas comprobaciones cubren parte de la ABI.

Se validan los sendprops `m_hViewModel`, `m_nModelIndex` y `m_nBody`, incluido
el proxy de este último. El desplazamiento de `m_hViewModel` se calcula
sumando la base de la tabla y la posición del primer elemento.

### Luz experimental de escopetas

La luz requiere un handle válido en `CTerrorPlayer::m_hActiveWeapon` y el
registro del evento `weapon_fire`. Las firmas de `server_srv.so` son
`CBaseAnimating::GetAttachmentByName`, que lee la posición del cañón, y
`TE_DynamicLight`, que envía la luz al bot maestro de SourceTV.

### Otras dependencias sensibles

Los campos `CHLTVServer::m_DemoRecorder`, `CBaseServer::stringTableCRC`,
`CHLTVServer::CClientFrameManager` y
`CFrameSnapshotManager::m_PackedEntitiesPool` afectan grabación y transiciones.
El subobjeto `CHLTVServer::CBaseServer` y los slots de challenge, conexión y
`FillServerInfo` afectan la entrada de espectadores. `CBaseClient::m_SteamID`
participa en la limpieza de sesiones. Una firma puede resolver correctamente
aunque el diseño de la clase o la convención de llamada haya cambiado.

El arranque también resuelve los exports Steam
`SteamInternal_CreateInterface`, `SteamInternal_GameServer_Init`,
`SteamGameServer_GetHSteamPipe` y `SteamGameServer_GetHSteamUser`.
Sus errores identifican la biblioteca y el símbolo.

## Contraste con el build 10097

En los binarios Linux x86 del build `10097` se localizaron los ocho símbolos
de la tabla y la extensión cargó con el gamedata original. En un SRCDS
aislado se verificó que un símbolo inexistente, una clave ausente y una
dirección derivada sin resolver imprimen la clave correspondiente en consola
y dejan la extensión en estado `<FAILED>` en `sm exts list`.

Después de actualizar el juego, comprueba en SRCDS el acceso de espectadores,
la escritura de demos y un cambio de capítulo antes de adoptar el gamedata.

`OpenSocketInternal` pertenece a la variante compilada con `TV_RELAYTEST`.
Es un ejemplo de un símbolo interno que cambia al recompilar el motor.
El gamedata experimental contiene `.constprop.117` y el build Linux
`10097` contiene `.constprop.102`. La búsqueda queda fuera de la carga habitual
y una coincidencia de nombre por sí sola deja pendiente verificar la ABI.

[Volver al funcionamiento de SourceTV](../README.md).
