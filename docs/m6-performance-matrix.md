# M6 · Matriz de rendimiento y compatibilidad (Most Wanted ReLifted)

Mediciones repetibles (3 pasadas consecutivas por configuración) en **Windows 10 x64 + Vulkan 1.1 nativo**, sobre la edición **Xbox 360 PAL Europa (`eu`)** con caché de shaders preparada en modo libre en ciudad (Rockport, ~2 350 llamadas de dibujo por fotograma, sombras, reflejos y cubemap activos).

## Equipo de referencia medido
- **SO:** Windows 10 x64 (`10.0.19045`)
- **CPU:** AMD Ryzen 7 5800X (8 núcleos)
- **GPU:** NVIDIA GeForce RTX 4060 Ti (Vulkan 1.1 nativo)
- **Script reproducible:** [bench_m6_performance.ps1](../tools/relifted/bench_m6_performance.ps1)

## Resultados medidos (3 pasadas por modo, caché preparada)

| Configuración | Pasadas válidas | FPS mediana | Tiempo de fotograma (mediana) | Tiempo de fotograma (P95 / P99)* | Peor fotograma estable (ciudad) | GPU mediana / P95 | CPU dibujo + Present | RAM pico máx. | Shaders traducidos en ciudad | Errores fatales |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **1280×720 @ 30 FPS** *(referencia)* | 3 / 3 | **30.0** | 33.33 ms | 35.71 / 35.71 ms | 34.7 ms (`0` > 40 ms) | 5.02 / 5.06 ms | 2.23 + 0.21 ms | 1 560 MB | 0 | 0 |
| **1920×1080 @ 60 FPS** *(objetivo)* | 3 / 3 | **60.0** | 16.67 ms | 18.12 / 18.12 ms | ~18.2 ms (`0` > 40 ms) | 4.70 / 4.98 ms | 2.29 + 0.19 ms | 1 564 MB | 0 | 0 |
| **2560×1440 @ 60 FPS** *(alta res.)* | 3 / 3 | **60.0** | 16.67 ms | 17.99 / 17.99 ms | **18.2 ms** (`0` > 40 ms) | 4.84 / 5.52 ms | 2.31 + 0.19 ms | 1 594 MB | 0 | 0 |

*\*Nota sobre P95/P99 y pausas > 100 ms:*
- **Arranque a menú:** `2.02–2.26 s`.
- **Pausa inicial > 100 ms analizada (requisito M6):** En todas las pasadas aparece exactamente **1 fotograma lento (`352–397 ms`)** justo al entrar en el primer fotograma de la ciudad (`estado=6`), debido a la subida síncrona inicial de **244 texturas de ciudad (~33.2 MB, 1 104 uploads = ~318 ms)**. A partir de ese fotograma de entrada, en conducción estable el peor fotograma medido cae a **18.1–18.2 ms a 60 FPS** con **`0` fotogramas > 40 ms**, **`0` pipelines creados** y **`0` shaders traducidos**.
- **Objetivo M6 (1080p @ 60 FPS):** cumplido en régimen estable (60.0 FPS constantes, 16.67 ms mediana, ≤ 18.2 ms peor fotograma estable, GPU ~4.7 ms con amplio margen).
- **Audio:** `0` cortes en 8 de las 9 pasadas (`65` tramas puntuales durante la carga inicial en la pasada 3 de 1080p@60, sin cortes durante conducción estable).

## Matriz de compatibilidad y modos

| Categoría | Configuración | Estado |
|---|---|---|
| **GPU / Drivers** | NVIDIA RTX 4060 Ti (Windows 10 x64, Vulkan 1.1) | **Medido y estable** (720p@30, 1080p@60, 1440p@60) |
| **GPU / Drivers** | AMD Radeon (Windows 10/11) | Sin probar físicamente *(pendiente de hardware)* |
| **GPU / Drivers** | Intel Arc / iGPU y portátiles híbridos | Sin probar físicamente *(enumeración y recuperación en modo seguro implementadas en M4)* |
| **Ventana / Pantalla completa** | Ventana, pantalla completa, minimizar/restaurar y cambio de foco | **Verificado** (M4 + M6, sin pérdida de dispositivo Vulkan ni ratón bloqueado) |
| **Recuperación segura** | Caída durante cambio de resolución o adaptador inválido | **Verificado** (`nfsmw_arranque_pendiente.flag` restaura 720p@30 ventana y `vulkan_device=-1`) |
| **Resoluciones / Frecuencias avanzadas** | 4K (3840×2160), 120/144 FPS y ultrawide | **Experimental / deshabilitado por defecto** hasta validación completa de memoria y físicas |

## Cómo repetir el benchmark

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/bench_m6_performance.ps1
```

Los registros en bruto y el JSON local se guardan exclusivamente en la carpeta privada fuera de Git.
