# Changelog

## [Unreleased]

### Añadido

- **SourceTV.** `sourcetv_support.vpk` muestra los brazos de los ocho supervivientes en primera persona y sustituye a `sourcetv_survivor_arms.vpk`. La extensión activa la selección por defecto en Linux x86 compatible. Make genera y valida el VPK.

- **SourceTV.** Luz experimental en el cañón de las escopetas para Linux x86 compatible. Se activa con `tv_muzzle_light 1` y se prueba con un VPK separado.

### Cambiado

- **SourceTV.** Survivor Arms y Muzzle Light comprueban por separado la
  compatibilidad del motor al arrancar. Se retira la restricción por número
  de compilación. Si falla una comprobación, la consola identifica la causa
  y la transmisión continúa sin la función afectada.

- **Distribución.** ZIP Linux y Windows para L4D2 x86 con la extensión, el VSP y
  los recursos de carga. El ZIP incluye el README del proyecto y se verifica
  contra los binarios y dependencias de la compilación.

### Corregido

- Un fallo al preparar o activar la extensión revierte las adquisiciones
  parciales, incluido el enlace con el servidor HLTV.

- **Demos.** Un registro de tablas o clases que excede el buffer o contiene
  datos inválidos se descarta con un diagnóstico antes de escribir al archivo.

- **Transmisión.** La actualización de PVS de jugadores para SourceTV
  admite listas de edicts desordenadas. La retención de frames acota entradas
  extremas y los mensajes de daño omiten los valores que exceden su formato.

- **Cambio de capítulo.** `tv_delaymapchange 1` espera a que SourceTV alcance
  el punto en que el juego pidió cargar el siguiente capítulo.

- **Carga.** Un fallo de arranque retira los hooks y bindings adquiridos.
  La biblioteca se anuncia tras activar las correcciones, y los reinicios
  de Steam sustituyen el hook de `LogOff` por el del contexto vigente.

- **Bindings.** Ante un fallo de gamedata, la consola identifica la sección,
  la clave, la plataforma y el módulo. La carga distingue firmas ausentes
  de selectores que no coinciden y se detiene antes de activar los hooks.

- **VSP.** La carga termina con éxito tras preparar las cvars, evitando el aviso
  de carga fallida en el arranque. El log conserva el recuento de cvars y el
  diagnóstico si falta la interfaz del motor. En Linux, el VSP enlaza tier0 directamente.

### Eliminado

- **INCOMPATIBLE.** Se retira Left 4 Dead del build y de los instaladores. Usa este ZIP únicamente con Left 4 Dead 2.

### Desarrollo

- CI ejecuta las regresiones nativas Linux x86 con ASan y UBSan y prueba
  las fronteras que usan el SDK en el job de compilación.
- El recibo de cobertura local detecta cambios en headers, dependencias,
  órdenes, toolchain y pruebas antes de importar los informes.

- Los pushes a `develop` y a la rama principal (`master` o `main`) publican
  los ZIP validados de Linux y Windows en Develop y Latest, respectivamente.

- GNU Make centraliza la preparación de dependencias, la compilación, las pruebas y el empaquetado local y en CI.
