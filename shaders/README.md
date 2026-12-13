# Shaders · Most Wanted ReLifted

Este directorio contiene el traductor de microcódigo de shaders Xenos (Xbox 360) a **SPIR-V** para el renderizador Vulkan 1.1 de **Most Wanted ReLifted**.

En el primer arranque en Windows, la aplicación extrae los contenedores de shaders directamente desde tu copia del juego (`.iso` o carpeta extraída), los traduce a SPIR-V con `XenosRecomp/spirv_recompiler.cpp` y empaqueta la biblioteca local `nfsmw_shaders_<edicion>.nfsp` sin depender de HLSL ni DXC externos.

| Archivo / carpeta | Función |
|---|---|
| `XenosRecomp/` | Traductor de microcódigo Xenos (`spirv_recompiler.cpp` genera SPIR-V directamente para Vulkan). |
| `nfsmw_contenedor.h` | Lector del formato de contenedores de shaders de 2005. |
| `nfsmw_buscar_contenedores.cpp` | Búsqueda de contenedores en los datos del disco y la imagen del ejecutable. |
| `nfsmw_empaquetar.cpp` | Empaquetado de la biblioteca local `nfsmw_shaders_<edicion>.nfsp`. |
| `nfsmw_lzx.cpp` | Descompresión LZX mediante `libmspack`. |
| `tests/` | Herramientas de validación SPIR-V (`nfsmw_spirv_check`). |

Consulta [LICENSE.md](LICENSE.md) y [../THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) para los avisos de licencia aplicables.
