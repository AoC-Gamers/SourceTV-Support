# Complementos de cliente para SourceTV

## SourceTV Support

El complemento principal añade los brazos de los ocho supervivientes a los modelos originales de armas y equipo en primera persona. La extensión SourceTV-Support selecciona la variante en el servidor.

### Activar la implementación nativa

En servidores Linux x86 compatibles, la selección de brazos está activa por defecto desde el primer mapa. `tv_survivor_arms 0` la desactiva. `sourcetv_survivor_arms_status` muestra los modelos procesados y las variantes empleadas al enviar frames de SourceTV.

La extensión guarda una copia del estado de cada modelo compatible al capturar el frame. Usa esa copia al serializar la transmisión para mantener la correspondencia con los frames retrasados. Los clientes conectados al puerto de juego reciben el estado original. Esta implementación se aplica a espectadores de SourceTV en vivo.

### Generar el VPK

Usa GNU Make, Python 3.10 o posterior y una instalación cliente de Left 4 Dead 2 en Steam. Indica la carpeta `Left 4 Dead 2`, que contiene `left4dead2/` y los directorios de las actualizaciones.

```sh
make build-vpk L4D2_DIR="/ruta/Steam/steamapps/common/Left 4 Dead 2"
make validate-vpk
```

El build comprueba los modelos contra los originales de la instalación. `validate-vpk` vuelve a abrir el archivo generado y verifica su inventario, CRC y variantes. El resultado es `dist/vpk/sourcetv_support.vpk`. Python solo se usa para generar y validar el archivo.

Si tienes una copia anterior de `sourcetv_survivor_arms.vpk`, muévela fuera de `dist/vpk/` antes de compilar y fuera de `left4dead2/addons/` antes de instalar. Ambos archivos reemplazan los mismos modelos. Copia `sourcetv_support.vpk` a `left4dead2/addons/` y reinicia el juego.

## Luz de disparo en primera persona

El [informe para Valve](../issues/muzzle-flash-report.md) describe la reproducción, la causa en el cliente y los resultados de ambas pruebas.

El prototipo para Linux x86 conserva la luz proyectada cuando la cámara de SourceTV sigue al dueño del arma en primera persona. Comprueba el dueño del modelo y el del arma antes de encender la luz. La partícula del cañón se procesa por su ruta habitual.

```sh
make build-client-muzzleflash L4D2_DIR="/ruta/Steam/steamapps/common/Left 4 Dead 2"
make test-client-muzzleflash
```

La compilación necesita GNU `as`, `ld` y Python. El generador verifica el SHA-256 del `client.so` de Steam y produce una copia de prueba en `dist/client/muzzleflash/client.so`, fuera de la instalación del juego. La prueba local ejecuta el filtro con dueños iguales y distintos y con una vista que la cámara no sigue.

### Prueba con el cliente original

El VPK experimental `sourcetv_muzzle_light.vpk` contiene una textura negra para la luz proyectada desde la cámara. Se genera de forma independiente del VPK de brazos.

```sh
make build-vpk VPK=muzzle-light L4D2_DIR="/ruta/al/juego"
make validate-vpk VPK=muzzle-light
```

En servidores Linux x86 compatibles, `tv_muzzle_light 1` envía una luz temporal desde el cañón de las escopetas al bot maestro de SourceTV. El valor predeterminado es `0`. `sourcetv_muzzle_light_status` muestra la cantidad enviada, las escopetas sin punto de anclaje y la última posición usada.

La instalación como addon ordinario cargó el paquete, pero el fogonazo original seguía apareciendo. En el perfil aislado se usó una copia del índice de recursos que daba prioridad a la textura del VPK. El cliente original leyó esa textura y dejó de proyectar el fogonazo desde la cámara. Ese reemplazo afecta todas las vistas de ese perfil.

En una prueba con Nick y Coach usando la misma escopeta, el pulso naranja de medio segundo se vio junto a Nick de cerca. Al alejar a Nick más de diez metros, la vista de Coach quedó sin el destello ajeno. El pulso tiene una intensidad y duración deliberadamente visibles para la prueba. La versión inicial, con un pulso más corto y tenue, no se distinguió de cerca.

## Añadir otro VPK

Cada complemento tiene su propio directorio en `client/vpks/<id>/` con `addoninfo.txt` y `manifest.json`. Su generador se registra en `scripts/build/vpk/build.py`. Las pruebas de empaquetado leen las rutas internas de los VPK en `dist/vpk/` y detectan reemplazos de un mismo archivo. Si dos correcciones necesitan editar el mismo recurso, se integran en un solo VPK.

El manifiesto de brazos ordena las variantes de los ocho supervivientes y declara los modelos compatibles. AMBuild genera la tabla C++ de la extensión con ese mismo manifiesto para que cada índice coincida con el del VPK.
