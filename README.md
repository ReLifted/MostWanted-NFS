# Most Wanted ReLifted

Recompilación estática nativa para **Windows 10/11 x64** con **Vulkan** de la versión de Xbox 360 de **Need for Speed: Most Wanted** (2005).

El código PowerPC original de tu propia copia del juego se traduce de forma estática a C++ y se ejecuta de forma nativa en Windows sin emulación de CPU ni GPU, de forma **100 % gratuita y sin conexión a red**.

> Este repositorio **no contiene archivos del juego, ni imágenes ISO, ni código C++ generado, ni shaders derivados, ni binarios compilados**. Cada usuario debe aportar su propia copia compatible del juego.

## Características

- **Ejecución nativa Windows x64 + Vulkan 1.1:** renderizador Vulkan nativo (`60 FPS` estables en 1080p y 1440p en equipo de referencia), audio SDL y decodificación WMV3 de cinemáticas con FFmpeg.
- **100 % local y sin pagos:** sin cuentas, sin tienda, sin telemetría, sin comprobador de actualizaciones ni tráfico de red (`0` conexiones TCP/UDP auditadas).
- **Controles PC limpios y contextuales:** separación automática entre menús/overlays (SMS, Pausa, Mapa, Blacklist) y conducción (`WASD`/Flechas, `Espacio` freno de mano, `Shift` nitro, `Ctrl` ralentí, `Enter` seleccionar/avanzar, `Esc` volver/pausa, `Retroceso` borrar), además de soporte para mando y volante.
- **Guardado protegido:** copias de seguridad atómicas (`actual` y `anterior`) con manifiestos de integridad FNV-1a y modo seguro automático ante fallos de arranque.
- **Lanzador integrado (español e inglés):** selección de ISO o carpeta extraída en modo de solo lectura, generación local de la biblioteca de shaders (`nfsmw_shaders_<edicion>.nfsp`), perfiles gráficos, controles, volante, gestión de partidas y trucos locales opcionales.
- **Protección del repositorio:** controles `pre-commit` y `pre-push` (`.githooks/`, `tools/relifted/check_repo_hygiene.py`) que bloquean imágenes de disco, ejecutables XEX, código generado, shaders derivados, binarios, partidas y rutas personales.

## Ediciones probadas

| Edición | Estado |
|---|---|
| Xbox 360 PAL Europa (`eu`, Title ID `454107D9`) | Compilación limpia, arranque Vulkan, guardado atómico y 1080p/1440p @ 60 FPS verificados |

## Documentación y pruebas

- **Guía de compilación (ES / EN):** [docs/building.md](docs/building.md)
- **Plan de desarrollo (M0–M7):** [PLAN.md](PLAN.md)
- **Cobertura local (M5):** [docs/m5-coverage-matrix.md](docs/m5-coverage-matrix.md)
- **Rendimiento y compatibilidad (M6):** [docs/m6-performance-matrix.md](docs/m6-performance-matrix.md)
- **Entrega, pruebas públicas y paquete redistribuible (M7):** [docs/m7-release-checklist.md](docs/m7-release-checklist.md)

### Comprobación rápida sin ISO (CI / máquina limpia)

```powershell
python -B -X utf8 tools/relifted/test_m7_public.py
```

## Licencia y avisos

Este proyecto se distribuye bajo licencia **GNU GPL v3.0** ([LICENSE](LICENSE)). Las licencias y avisos de las bibliotecas y componentes de terceros utilizados figuran en [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

*Need for Speed* y *Need for Speed: Most Wanted* son marcas registradas de Electronic Arts Inc. *Xbox 360* es una marca registrada de Microsoft. Este proyecto no está afiliado ni respaldado por ninguna de ellas.
