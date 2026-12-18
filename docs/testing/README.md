# Validación de SourceTV-Support en SRCDS

## Antes de probar

Usa un SRCDS de pruebas con las [dependencias de instalación](../installation/README.md).
Registra SO, versión y build de L4D2, versiones de Metamod:Source y SourceMod, revisión
disponible y SHA-256 de los ZIP y binarios cargados. Conserva logs, transcripciones y demos
fuera del instalador.

Para revisar una demo, copia el archivo `.dem` del servidor al directorio `left4dead2/` del
cliente y ejecuta `playdemo <nombre>` en su consola. Verifica la reproducción hasta el cierre.

## Escenarios

| Escenario | Resultado esperado |
| --- | --- |
| Primer mapa | Con el VDF de Support y `+tv_enable 1`, el log muestra el resultado del VSP y el recuento de cvars. **SourceTV Support** figura en `sm exts list`. Un espectador puede entrar en el primer mapa. |
| Transmisión y grabación | Con un jugador y un espectador, inicia y cierra una demo y comprueba que se reproduce. Repite tras un cambio de mapa y comprueba que SourceTV vuelve a emitir. |
| Convivencia | Carga Support y Manager en ambos órdenes. Descarga y recarga cada extensión mientras la otra sigue activa. Reconecta al espectador y comprueba mensajes locales, grabación y rechazo de pantalla dividida. |
| Dependencias | Retira y restablece BinTools y SDKTools en la instancia de pruebas. Comprueba que Support retira las llamadas a BinTools cuando se descarga y que el servidor conserva el estado esperado. |
| Steam | Comprueba el estado de Steam antes y después de `tv_stop`. Al cerrar SourceTV, el jugador y la sesión Steam del servidor principal deben seguir activos. Si la instalación usa SteamWorks, repite con las dos extensiones cargadas. Registra por separado el cierre de SRCDS. |

En Linux, `make test-vsp` comprueba el binario del VSP y su interfaz de carga con el SDK fijado.
`make test-abi` comprueba un hook manual de SourceHook con un proveedor controlado. Consulta las
[pruebas automatizadas](../../tests/README.md) para sus alcances y requisitos.

## Funciones visuales en Linux x86

Prueba local del 18 de diciembre de 2026 con SourceTV Support 0.11.0,
L4D2 2.2.4.3 (build 10097), Metamod:Source 1.12.0-dev+1231, SourceMod
1.12.0.7255 y SteamWorks 1.2.5. SRCDS aislado con `+tv_enable 1`.

- En `c1m1_hotel`, comprueba que `sourcetv_survivor_arms_status` indique
  `hooks=ready enabled=1`. Con bots supervivientes, `captured` aumentó de
  140 a 203. Tras `changelevel c9m1_alleys` alcanzó 296 y la emisión siguió activa.
- Con un bot equipado con una escopeta de corredera, se generó un evento
  `weapon_fire` de prueba por paso. En `sourcetv_muzzle_light_status`, el
  contador `sent` quedó en 0 con la luz desactivada, pasó a 1 al activar
  `tv_muzzle_light 1` y a 2 después del cambio de mapa. No faltaron anclajes.
- En cuatro arranques independientes se retiró una clave de brazos, se usó
  una firma de brazos inexistente y se sustituyeron firmas de luz por un
  símbolo incorrecto o de otro módulo. Cada caso produjo un diagnóstico
  `[STVS]`. La otra función y la emisión permanecieron disponibles.

El laboratorio no tuvo espectadores. Quedan fuera de esta prueba el envío
de variantes de brazos al cliente, la comprobación visual y otros builds.
