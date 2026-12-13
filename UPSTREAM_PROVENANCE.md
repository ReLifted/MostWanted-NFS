# Procedencia y cambios (Upstream Provenance)

Este repositorio (`ReLifted/MostWanted-recomp`) parte de una importación revisada del código fuente público de **NFSMW-Recompiled**, adaptada para Windows x64 (Vulkan), edición Xbox 360 PAL Europa y ejecución completamente offline y gratuita.

## Base importada

- **Proyecto de referencia:** [madelrandel-blip/NFSMW-Recompiled](https://github.com/madelrandel-blip/NFSMW-Recompiled)
- **Revisión (commit) importada:** `59a0f23ba19d826a2978443dfc2f8b2a96dd415f`
- **Fecha de importación:** 2026-12-13
- **Licencias conservadas:**
  - [LICENSE](LICENSE) (GNU GPL v3.0 para la aplicación y herramientas)
  - [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) (créditos y licencias de `nfsmw-nx` por StevensND, `ReXGlue SDK` v0.10.0 `c94f5ebdcb3c9d1a460ca48e04f9758448f8d518` por Tom Clay y colaboradores de Xenia, `XenosRecomp` por hedge-dev, FFmpeg, libmspack y demás bibliotecas de terceros).

## Elementos omitidos en la importación

Para mantener el repositorio enfocado en Windows x64, sin servicios externos ni activos heredados de terceros:

- `site/` — sitio web heredado y sus imágenes/portadas.
- `.github/workflows/pages.yml` y `.github/workflows/release.yml` — flujos de publicación ligados al repositorio privado y GitHub Pages del proyecto original.
- `app/android/` y `tools/android_build.sh` — empaquetado e iconos de Android fuera del alcance de Windows.
- `app/resources/nfsmw.ico` — sustituido por un icono original de ReLifted.

## Cambios propios de ReLifted (M0 / M1)

1. **Arte propio del lanzador (`app/resources/arte/` y `app/resources/nfsmw.ico`):** reemplazado el arte incrustado de `site/assets/arte` por gráficos vectoriales/geométricos originales de ReLifted y actualizado `app/CMakeLists.txt` y `app/resources/nfsmw.rc`.
2. **Protección de copia y auditoría de repositorio (`tools/relifted/check_repo_hygiene.py`, `.githooks/`):** bloqueo automático en `pre-commit` y `pre-push` contra imágenes de disco, ejecutables XEX, código generado, shaders derivados, binarios, archivos comprimidos, partidas, volcados y rutas personales.
3. **Herramientas locales de ReLifted (`tools/relifted/`):** verificación de ISO/carpeta en modo de solo lectura, caché reproducible de herramientas y dependencias fuera de Git, y generación/compilación para PAL Europa (`eu`).
