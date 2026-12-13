# Compilación en Windows x64 (Vulkan)

La construcción se divide en dos fases, siempre en un directorio privado **fuera de Git**:

1. Verificar la copia original en modo de solo lectura y generar el código C++ desde tu `default.xex`.
2. Compilar el anfitrión (`nfsmw.exe`), el módulo de la edición (`nfsmw_eu.dll`) y el iniciador (`Most Wanted ReLifted.exe`) con Clang 20 y Vulkan.

El código generado y los ejecutables resultantes contienen código derivado de tu disco y **nunca deben subirse al repositorio ni redistribuirse**.

## Requisitos

- Windows 10/11 x64 y GPU compatible con Vulkan 1.1+
- LLVM/Clang 20 (`clang`, `clang++`, `lld-link`)
- Visual Studio Build Tools con C++ y Windows SDK 10
- CMake 3.25+, Ninja y Python 3.10+
- Tu propia copia compatible del juego (`.iso` o carpeta extraída con `default.xex`, `NFS/` y `Movies/`)

## Flujo recomendado (PAL Europa)

### 1. Activar los hooks locales anti-fugas

```powershell
git config core.hooksPath .githooks
python -B -X utf8 tools/relifted/test_repo_hygiene.py
```

### 2. Verificar tu copia en modo solo lectura

```powershell
python -B -X utf8 tools/relifted/verify_game_copy.py "<ruta a tu .iso o carpeta>" --workspace "<carpeta privada local>"
```

### 3. Configurar rutas privadas fuera de Git

Crea un archivo privado `config.local.json` fuera del repositorio (por ejemplo en `D:\ReLifted\MostWanted-local\config.local.json`) con las rutas a tu repositorio, espacio de trabajo privado, copia ISO y herramientas:

```json
{
  "schema_version": 1,
  "project_root": "D:\\ReLifted\\MostWanted-recomp",
  "local_root": "D:\\ReLifted\\MostWanted-local",
  "iso_path": "<ruta a tu ISO de Xbox 360 PAL Europa>",
  "edition": "eu",
  "tools": {
    "llvm_dir": "D:\\ReLifted\\MostWanted-local\\tools\\llvm-20.1.8",
    "vs_buildtools": "C:\\Program Files (x86)\\Microsoft Visual Studio\\18\\BuildTools",
    "thirdparty_cache": "D:\\ReLifted\\MostWanted-local\\cache\\rexglue-sdk-v0.10.0"
  }
}
```

### 4. Compilar el proyecto completo

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/build_eu.ps1 -ConfigPath "D:\ReLifted\MostWanted-local\config.local.json" -CleanWorktree -CleanBuild -Jobs 8
```

El script:
1. Ensambla una copia privada del SDK con la caché offline de terceros (`tools/relifted/prepare_sdk.py`).
2. Compila el generador `rexglue.exe` en privado si todavía no existe.
3. Extrae `default.xex` al espacio temporal privado, genera `rexglue.cmake`, traduce y verifica direcciones PAL Europa, ejecuta `rexglue codegen`, `tools/llamadas_directas.py` y `tools/copia_literal.py` (`tools/relifted/prepare_eu_tree.py`).
4. Compila `nfsmw.exe`, `nfsmw_eu.dll` y `Most Wanted ReLifted.exe` con Clang 20 y Vulkan.

En el primer arranque, la aplicación genera automáticamente la biblioteca de shaders `nfsmw_shaders_eu.nfsp` a partir de tu ISO.
