# ReLifted · Most Wanted para Windows

Plan de desarrollo del 13 de diciembre de 2026 · Xbox 360 PAL Europa · Windows 10 y 11 x64 · Vulkan

## Objetivo de la primera versión

Que una persona con su propia copia compatible pueda preparar el juego en su PC, jugar toda la campaña, guardar y continuar, completar los desafíos y jugar carreras locales sin conectarse a ningún servicio. Todas las funciones de ReLifted serán gratuitas. La copia del juego la aporta cada jugador.

El primer hito jugable será **arrancar con la edición europea, terminar una carrera, guardar, cerrar el proceso y volver a cargar el perfil con la red deshabilitada**. Para considerar terminado el proyecto hará falta validar todos los modos locales y la campaña hasta el final.

## Distribución local en el disco D

| Ruta | Uso |
|---|---|
| `D:\ReLifted\MostWanted-recomp` | Raíz del proyecto. Única carpeta que usará Git |
| `D:\ReLifted\MostWanted-local\tools` y `cache` | Herramientas, dependencias y cachés |
| `D:\ReLifted\MostWanted-local\build`, `generated` y `tmp` | Copia temporal de trabajo, archivos generados, compilación y pruebas |
| `D:\ReLifted\MostWanted-local\profiles` y `logs` | Partidas, preferencias y diagnóstico privado |

La ISO original se queda donde está. El preparador guardará su ubicación solo en la configuración privada. Los procesos de construcción usarán los temporales del disco D y rutas configurables para otros equipos. No se modificarán las variables globales de Windows. La primera ejecución comprobará espacio libre y permisos de escritura antes de generar archivos grandes.

En el equipo de referencia se han detectado Windows 10 x64, Ryzen 7 5800X, 32 GiB de RAM y una RTX 4060 Ti con Vulkan 1.4.357. Están disponibles Git, Python 3.10, Build Tools 18, Windows SDK 10.0.26100.0, CMake 4.2.3 y Ninja 1.12.1. Los dos últimos están en Build Tools. Falta localizar o preparar Clang 20 y validar la compatibilidad con estas herramientas, ya que la [guía original](https://github.com/madelrandel-blip/NFSMW-Recompiled/blob/main/docs/building.md) usa Build Tools 2022.

## Qué sabemos y qué falta demostrar

- [x] Se han creado el repositorio local en D, la rama inicial `main` y los directorios privados fuera de Git. El remoto `origin` apunta a [ReLifted/MostWanted-recomp](https://github.com/ReLifted/MostWanted-recomp). No se ha publicado ningún archivo.
- [x] Se ha comprobado con `git check-ignore` que 20 rutas de ejemplo quedan excluidas, incluidas imágenes de disco, archivos XEX, código generado, módulos, partidas y volcados. La simulación de `git add` solo propone el plan y las exclusiones. Los controles contra adiciones forzadas de M0 quedan pendientes.
- [x] La imagen facilitada tiene una partición de Xbox 360, un ejecutable XEX2 con identificador de título `454107D9` y los directorios de datos y películas. La lectura se hizo directamente desde la ubicación original.
- [x] El SHA-256 de `default.xex` coincide con la entrada `eu` de la [tabla de ediciones](https://github.com/madelrandel-blip/NFSMW-Recompiled/blob/59a0f23ba19d826a2978443dfc2f8b2a96dd415f/app/src/edicion.cpp#L33-L40). Se comprobaron los límites de los 15 archivos de datos y las 36 películas en la imagen. Esto identifica la edición, pero quedan por verificar la integridad del contenido y su reproducción.
- [x] Las 36 películas llevan la etiqueta `english_pal`. El lanzador se ofrecerá en español e inglés. Comprobar qué idiomas de texto y voz incluye esta edición antes de anunciarlos.
- [x] La [versión publicada 1.0.2](https://github.com/madelrandel-blip/NFSMW-Recompiled/releases/tag/v1.0.2) anuncia PAL Europa en inglés. El [código de selección del módulo](https://github.com/madelrandel-blip/NFSMW-Recompiled/blob/59a0f23ba19d826a2978443dfc2f8b2a96dd415f/app/src/edicion.h) exige un módulo propio para esta edición.
- [x] Se ha demostrado que se puede construir y ejecutar el módulo europeo (`nfsmw_eu.dll`) con la ISO europea como único material del juego y herramientas públicas en dos compilaciones limpias independientes, generando `nfsmw_shaders_eu.nfsp` desde la ISO y llegando al menú 3D con Vulkan, audio y mando virtual sin diferencias en los reemplazos nativos.

## Arquitectura y alcance

Partir del código público de [NFSMW-Recompiled, revisión 59a0f23](https://github.com/madelrandel-blip/NFSMW-Recompiled/tree/59a0f23ba19d826a2978443dfc2f8b2a96dd415f). Usar v1.0.2 para investigar regresiones. Mantener el SDK ReXGlue adaptado por el proyecto, la traducción estática de PowerPC a C++, el renderizador Vulkan, el lector de ISO y el soporte de audio, vídeo y controles. Separar las modificaciones de ReLifted por componente para poder incorporar correcciones posteriores.

| Componente | Responsabilidad | Dónde queda |
|---|---|---|
| Preparador | Validar la copia, revisar herramientas, generar y compilar el módulo de la edición | Código público y espacio de trabajo privado |
| Lanzador | Elegir copia, configurar gráficos y controles, gestionar perfiles y diagnosticar errores | Código público, configuración local |
| Anfitrión de Windows | Cargar el módulo validado y controlar el ciclo de ejecución | Fuentes públicas, módulo compilado localmente |
| Juego y renderizado | Ejecutar la lógica recompilada, leer datos de la imagen y crear la caché gráfica | Datos, código generado y caché privados |
| Pruebas | Comprobar herramientas con datos sintéticos y validar la partida real por separado | Pruebas públicas y resultados del juego locales |

Conservar los perfiles de calidad, ajustes de color, remapeo, vibración, soporte de volante, gestión de partidas y trucos locales opcionales del proyecto de referencia. Los trucos estarán desactivados de fábrica y se probarán en perfiles separados. En las fuentes públicas revisadas no se identificó un sistema de cobro. Quedan fuera las tiendas, cuentas, ventajas de pago, suscripciones, anuncios y dependencias de servicios externos.

Esta versión excluye Xbox Live, LAN, servidores, juego por Internet, clasificaciones remotas, nube, telemetría y actualizaciones automáticas. La pantalla dividida entre dos personas en el mismo PC forma parte del alcance local. No se trabajará en otras plataformas durante esta etapa.

## M0 · Proteger la copia y preparar el entorno

1. Mantener la ISO en su ubicación original y abrirla en modo de solo lectura. Guardar la ruta en la configuración privada. Dejar fuera del repositorio también los directorios temporales, la caché de dependencias, los perfiles y los registros.
2. Preparar una importación revisada del código con procedencia, autores, fecha y cambios documentados. Conservar [GPL-3.0](https://github.com/madelrandel-blip/NFSMW-Recompiled/blob/main/LICENSE) y los [avisos de terceros](https://github.com/madelrandel-blip/NFSMW-Recompiled/blob/main/THIRD_PARTY_NOTICES.md). Revisar iconos, imágenes y recursos incrustados. Usar material gráfico propio en el lanzador y omitir la web y los flujos de publicación heredados.
3. Añadir exclusiones de Git y un control local antes de cada commit y envío. Revisar rutas, extensiones, firmas binarias, tamaño y objetos nuevos del historial, incluidos archivos comprimidos. Rechazar ISO, XEX, datos extraídos, C++ generado, copias literales, shaders derivados, módulos, ejecutables, partidas, volcados y archivos con rutas personales. Probar el bloqueo con archivos ficticios, incluso si se añaden a la fuerza. La integración continua será una segunda comprobación.
4. Preparar un entorno reproducible con Clang 20, CMake, Ninja, Python, herramientas de C++ y SDK de Windows. Fijar las dependencias de ReXGlue al [commit usado por el proyecto](https://github.com/madelrandel-blip/NFSMW-Recompiled/blob/main/tools/fetch_thirdparty.py). Verificar enlaces de libmspack, rutas largas, bibliotecas y compatibilidad del compilador con una aplicación mínima. Preparar una caché que permita repetir el proceso sin red.

**Criterio de salida.** El entorno compila una prueba nativa y detecta Vulkan. Los controles locales rechazan los archivos de prueba restringidos. El repositorio de destino `ReLifted/MostWanted-recomp` puede revisarse sin que contenga material del disco.

## M1 · Resolver la compilación PAL Europa

El [flujo de publicación de referencia](https://github.com/madelrandel-blip/NFSMW-Recompiled/blob/59a0f23ba19d826a2978443dfc2f8b2a96dd415f/.github/workflows/release.yml) usa un repositorio privado y genera primero la edición española. La matriz visible contiene `es` y `usa`. Las [herramientas de conversión](https://github.com/madelrandel-blip/NFSMW-Recompiled/blob/59a0f23ba19d826a2978443dfc2f8b2a96dd415f/tools/editions/crear_arbol.py) trasladan direcciones desde la española. Cambiar solo el nombre de la DLL o la opción de CMake dejaría direcciones sin validar.

1. Construir un verificador de ISO y carpeta extraída. Confirmar firma, título, edición, rangos, archivos necesarios, espacio disponible y permisos antes de escribir. Distinguir imagen truncada, edición desconocida y caché incompatible. Permitir cancelar y reanudar sin alterar el original.
2. Compilar el generador del SDK en un directorio privado. Comprobar que genera `rexglue.cmake` desde su [plantilla pública](https://github.com/madelrandel-blip/NFSMW-Recompiled/blob/main/sdk/resources/templates/init/rexglue_cmake.inja). Usar una copia temporal del árbol para las herramientas que escriben junto a las fuentes.
3. Crear un manifiesto específico para `eu` y obtener un primer inventario de funciones de la copia europea. Identificar las direcciones usadas por la configuración, funciones nativas, tablas, llamadas indirectas y sustituciones gráficas. Buscar correspondencias públicas verificables y confirmar cada una sobre la edición local.
4. Si faltan correspondencias, obtenerlas directamente de la edición europea por subsistema. Empezar por arranque, archivos, entrada y presentación. Verificar destinos de llamadas, campos de estructuras y referencias a datos antes de activar cada sustitución. Mantener la versión traducida cuando sea válida y falte una optimización. Detener la construcción ante una dirección esencial ambigua e informar de la función pendiente.
5. Generar en privado las llamadas directas y las copias literales verificadas para esta edición. Compilar el anfitrión `nfsmw.exe` y `nfsmw_eu.dll` con `NFSMW_EDICION=eu`. Cargar únicamente el módulo que corresponde a la copia. Crear la biblioteca de shaders desde la ISO, con caché separada por edición y versión del traductor.
6. Repetir desde un directorio vacío con las dependencias ya disponibles, sin acceso a repositorios privados, otra edición ni artefactos de una compilación anterior. Registrar las versiones y los resultados en local.

**Criterio de salida.** Dos construcciones limpias producen un módulo europeo que llega al menú con imagen, sonido y controles. Si falla la conversión, continuar de forma independiente con el lanzador, el aislamiento de red y las pruebas sintéticas. La compatibilidad con la ISO seguirá pendiente hasta superar esta prueba.

## M2 · Lanzador gratuito y ejecución sin red

Iniciar este trabajo en cuanto estén disponibles las fuentes de M0. Aplicar los cambios de red antes de ejecutar por primera vez el juego de M1.

- Quitar del lanzador la [consulta de actualizaciones](https://github.com/madelrandel-blip/NFSMW-Recompiled/blob/main/app/src/lanzador/actualizacion.cpp), el hilo que la inicia, las descargas, los botones externos y la dependencia directa de WinHTTP. Mostrar la versión desde los metadatos de compilación. Abrir únicamente carpetas y documentación locales.
- Revisar los servicios de red del SDK, en particular [XAM](https://github.com/madelrandel-blip/NFSMW-Recompiled/blob/main/sdk/src/kernel/xam/xam_net.cpp). Conservar las funciones que el juego necesita llamar, devolver estado desconectado sin esperar una respuesta externa y completar las solicitudes asíncronas. Probar que el perfil local, los mandos y el guardado siguen funcionando.
- Ocultar las entradas de red del menú donde sea viable. Si el juego invoca alguna de ellas, volver al menú local sin bloqueos o reintentos. Mantener el modo de dos jugadores en la misma máquina.
- Preparar un asistente en español e inglés con selección de ISO o carpeta, progreso de preparación, diagnóstico de incompatibilidades, modo seguro, restauración de ajustes y acceso a las partidas. Nunca pedir credenciales. Revisar todas las opciones también con mando.
- Separar la obtención inicial de herramientas públicas de la ejecución del producto. Permitir suministrar herramientas y dependencias desde disco. El preparador, con la caché completa, y el juego deben poder funcionar en un equipo aislado.

**Criterio de salida.** Repetir preparación, inicio, carrera, guardado, F1, segundo inicio y cierre con la red deshabilitada. Repetir con conexión disponible y registrar por proceso las consultas DNS, intentos de conexión y puertos de escucha del lanzador, juego y procesos hijos. El resultado exigido es cero en los tres contadores. Conservar las trazas solo en local.

## M3 · Primera partida jugable y protección del progreso

1. Empezar con 1280 × 720, límite de 30 FPS, ajustes conservadores y el mando o el teclado disponibles. Registrar GPU elegida, tiempos por fase, primer fotograma y errores. Probar con y sin caché de shaders. Evitar que un ajuste defectuoso se reaplique indefinidamente.
2. Crear un perfil nuevo, completar una carrera rápida con resultados, entrar en modo Carrera, conseguir un primer avance guardable, cerrar por completo, reiniciar y verificar perfil, coche, dinero y progreso. Mantener el progreso de Carrera separado de las marcas de carrera rápida.
3. Implementar escritura temporal, validación, reemplazo atómico y copia de la última partida válida. Probar archivos dañados, interrupción durante el guardado, disco lleno simulado, importación fallida y recuperación. Hacer las pruebas destructivas únicamente sobre copias desechables.
4. Probar cinco ciclos consecutivos de juego, vuelta al lanzador y nueva partida. Verificar que se liberan el dispositivo de audio, la ventana, los recursos de Vulkan y los mandos.

**Criterio de salida.** Repetir el primer hito jugable desde una instalación limpia, con red deshabilitada, sin pérdida de progreso y sin necesidad de editar archivos manualmente.

## M4 · Fallos conocidos y pruebas de regresión

Estos son informes del proyecto original. Todavía no se han reproducido en ReLifted. Para cada uno, registrar versión, edición, GPU, controlador, ajustes y pasos. Comparar la revisión de partida y el cambio propuesto en las mismas condiciones. Un caso sin reproducir queda pendiente de verificación.

| Prioridad e informe | Prueba y resultado exigido |
|---|---|
| P0 · [Cierre al iniciar, #55](https://github.com/madelrandel-blip/NFSMW-Recompiled/issues/55) | Probar arranque directo, perfiles nuevos y existentes, rutas con espacios y caracteres acentuados. Localizar la primera operación fallida. Una copia incompleta debe producir un diagnóstico legible. |
| P0 · [Bloqueo con NVIDIA dedicada, #50](https://github.com/madelrandel-blip/NFSMW-Recompiled/issues/50) | Enumerar adaptadores, comprobar capacidades y memoria, probar selección manual y recuperación en modo seguro. Validar por separado un portátil híbrido. La RTX de escritorio solo cubre parte del caso. |
| P0 · [Se oye el juego pero se sigue viendo el lanzador, #52](https://github.com/madelrandel-blip/NFSMW-Recompiled/issues/52) | Verificar el primer fotograma al jugar por segunda vez, tras F1, minimizar, restaurar y alternar pantalla completa. Confirmar que el lanzador deja de dibujar al entrar al juego. |
| P1 · [Cinemática de arresto, #47](https://github.com/madelrandel-blip/NFSMW-Recompiled/issues/47) | Repetir la detención a 1080p y 60 FPS con MSAA 4× y FSR1, luego aislar cada ajuste. Comprobar imagen, sonido, sanción y vuelta al juego. |
| P1 · [Pintura, reflejos y brillo solar, #41](https://github.com/madelrandel-blip/NFSMW-Recompiled/issues/41) | Comparar en la misma escena pintura mate, brillante y metalizada en tienda y calle. Validar reflejos, color del sol y filtrado anisotrópico. Guardar capturas comparables solo en local. |
| P1 · [Reinicio con Y, #42](https://github.com/madelrandel-blip/NFSMW-Recompiled/issues/42) | Comprobar el comportamiento original en cada modo que permite reinicio. Validar botón, indicación en pantalla, teclado y reasignación. |
| P2 · [Arranque en 4K, #46](https://github.com/madelrandel-blip/NFSMW-Recompiled/issues/46) | La rama de referencia [retiró 4K](https://github.com/madelrandel-blip/NFSMW-Recompiled/commit/7a0165011). Probar por separado salida e imagen interna a 3840 × 2160. Recuperar el último modo fiable si falla. Habilitarlo solo tras validar memoria, interfaz y estabilidad. |

P0 bloquea las pruebas normales. P1 bloquea la versión estable si afecta a una función anunciada. P2 puede quedar experimental. Tratar un bloqueo de campaña, una pérdida de partida o un intento de conexión como P0. Las incidencias exclusivas de otras plataformas solo se trasladarán si aparecen en Windows.

## M5 · Cobertura de todo el juego local

Crear una hoja de pruebas por modo. Registrar la edición, la versión, el equipo, el estado inicial, el resultado y la forma de repetir cada prueba. Para agilizar las regresiones, mantener puntos de control privados en distintos tramos de la campaña. Completar al menos una pasada continua desde un perfil nuevo, sin trucos ni partidas importadas.

- [ ] **Carrera.** Prólogo, selección y compra de coches, refugio, mapa, tiendas, talleres, exploración libre, hitos, recompensas, fichas, los 15 rivales de la Blacklist, persecución final, créditos y reapertura de la partida terminada. Verificar el guardado tras cada rival.
- [ ] **Persecuciones.** Subidas de nivel de búsqueda, refuerzos, cambios de zona, evasión, arresto, multas, incautación y recuperación de vehículos. Validar que el progreso persiste tras volver al escritorio.
- [ ] **Carrera rápida y desafíos.** Completar los tipos de carrera disponibles, probar las rutas y condiciones especiales, resultados, récords, reinicios y abandonos. Completar y registrar cada evento de la serie de desafíos disponible en la edición europea.
- [ ] **Garaje y personalización.** Mis coches, concesionario, piezas, prestaciones, ajustes, pintura, vinilos, previsualización, compra, devolución al garaje y persistencia de los cambios.
- [ ] **Pantalla dividida.** Dos mandos distintos, incorporación del segundo jugador, selección de coches, carrera, pausa, desconexión y reconexión, revancha y regreso al modo individual. Revisar cámaras, interfaz y entrada independiente según los [modos locales del manual de Xbox 360](https://www.videogamemanual.com/xbox360/Need%20for%20Speed-%20Most%20Wanted%20%282005%29.pdf#page=8).
- [ ] **Audio y vídeo.** Comprobar logos, películas, diálogos, radio policial, música, motor a altas revoluciones y mezcla con varios vehículos. Saltar escenas, pausar, cambiar el dispositivo de audio y comprobar sincronización después de una sesión larga.
- [ ] **Accesibilidad y periféricos.** Perfiles separados, teclado, mando, reasignación de gatillos, zonas muertas, vibración, volante y pedales. Validar escalado de interfaz y navegación del lanzador sin ratón. Indicar qué dispositivos se probaron físicamente.

## M6 · Rendimiento y compatibilidad

Establecer una referencia a 30 FPS. El objetivo principal en el equipo de referencia será 1080p a 60 FPS estables. Medir a 720p, 1080p y 1440p en ciudad, persecución con tráfico, salida de carrera, lluvia y taller. Probar ventana, pantalla completa, cambio de foco, varios monitores y escalado de Windows. Registrar por separado la primera ejecución y las siguientes.

- Repetir cada recorrido tres veces. Guardar tiempos de carga, mediana y percentiles 95 y 99 del tiempo por fotograma, uso máximo de RAM y memoria gráfica, recompilaciones de shaders y bloqueos. Como umbral inicial a 60 FPS, buscar un percentil 95 de hasta 18 ms y un percentil 99 de hasta 25 ms en conducción con caché preparada. Revisar cualquier pausa superior a 100 ms.
- Comparar cronómetros, aceleración, manejo, IA, físicas y cinemáticas con la referencia a 30 FPS. Ofrecer 120 y 144 FPS únicamente en los modos verificados. Ajustar primero la estabilidad de la simulación y después la frecuencia de presentación.
- Probar en Windows 10 y 11, con NVIDIA, AMD e Intel según el hardware disponible. Publicar una matriz que distinga resultados medidos, problemas conocidos y configuraciones sin probar. Mantener 4K, relaciones de aspecto adicionales y frecuencias sin verificar como experimentales o deshabilitadas.
- Si el juego se cierra durante un cambio de resolución o adaptador, volver al último modo válido en el siguiente inicio. Invalidar con seguridad cachés obsoletas o incompletas.

## M7 · Entrega y mantenimiento

1. **Pruebas públicas.** Ejecutar la construcción de herramientas y las pruebas de formatos, errores, configuración, migraciones y guardados con archivos sintéticos. Comprobar la política de exclusión sin credenciales del juego. Ningún agente de integración necesita la ISO.
2. **Pruebas locales.** Repetir la compilación europea, el recorrido corto, las incidencias de M4 y la matriz de M5 y M6. Conservar en privado volcados, capturas, partidas y datos derivados. Exportar únicamente conclusiones y métricas revisadas.
3. **Paquete público.** Generar desde una lista explícita de archivos permitidos. Incluir fuentes redistribuibles, herramientas propias, instrucciones en español e inglés, versiones de dependencias, licencias y comprobaciones de integridad. Revisar el contenido descomprimido. Excluir el módulo de juego y cualquier binario con código del disco, de acuerdo con la [guía de construcción](https://github.com/madelrandel-blip/NFSMW-Recompiled/blob/main/docs/building.md).
4. **Prueba de instalación.** En una cuenta de Windows limpia, preparar la copia desde el paquete y la caché de dependencias, jugar y actualizar manualmente. Confirmar que las partidas sobreviven al cambio de versión, a la restauración de la anterior y a la desinstalación del programa.

### Criterios propuestos para la versión 1.0

- [ ] Compilación local desde la única copia europea, repetida sin datos privados del proyecto original.
- [ ] Preparación con caché, lanzamiento, juego y salida sin tráfico de red, pagos ni cuentas.
- [ ] Veinte arranques y veinte ciclos de carrera y vuelta al menú en el equipo de referencia sin cierres, bloqueos ni pérdidas de partida. Incluir una sesión de al menos dos horas.
- [ ] Campaña y desafíos completados, pantalla dividida validada, controles y recuperación de partidas probados. Cero P0 y P1 pendientes en el alcance anunciado.
- [ ] Resultados de rendimiento publicados por configuración probada. Ninguna promesa de compatibilidad para hardware pendiente de prueba.
- [ ] Inspección local del historial que se vaya a enviar y del paquete final. Cero archivos del juego, datos privados o artefactos derivados.

**Siguiente entrega.** Un verificador local que indique la edición, las herramientas que faltan y el espacio disponible, junto con una prueba de generación del módulo europeo en D. Desarrollar M2 durante esa comprobación. Tras la primera partida de M3, resolver primero los P0 de M4 y ejecutar M5 y M6 con cada corrección relevante. Antes de fijar una fecha de entrega, medir el trabajo pendiente de adaptación europea en M1. El multijugador en red queda fuera de esta planificación.
