# M5 · Matriz de cobertura local (Most Wanted ReLifted)

Registro público de pruebas de cobertura local para **Windows x64 + Vulkan (edición PAL Europa)**. Todas las pruebas se ejecutan de forma completamente offline sobre copias locales desechables de partidas, sin telemetría ni tráfico de red.

## Entorno de referencia
- **Plataforma:** Windows 10/11 x64
- **Backend gráfico:** Vulkan 1.1 nativo (GPU dedicada NVIDIA RTX 4060 Ti)
- **Edición probada:** Xbox 360 PAL Europa (`eu`)
- **Script reproducible:** [test_m5_coverage.ps1](../tools/relifted/test_m5_coverage.ps1)

## Resultados por bloque funcional

| Bloque M5 | Alcance verificado | Estado | Evidencia / Notas |
|---|---|---|---|
| **Carrera (prólogo, modo libre y guardado)** | Prólogo completo, creación y carga de perfil, entrada a mundo libre (`estado=6`), guardado atómico con manifiesto FNV-1a (`actual`/`anterior`) y recarga sin corrupción | Verificado (tramo inicial + persistencia) | Verificado mediante `M5.1` (`test_m5_coverage.ps1`) y partida interactiva. Campaña completa hasta Blacklist #1 y créditos pendiente de pasada continua manual. |
| **Overlays en juego (SMS, Pausa, Mapa, Blacklist)** | Detección automática de pantallas modales `FEPackage` (`priority < 100`) sobre `estado=6`: conmutación de teclado a modo menú (`Esc` = `B` Volver/Done, `Enter` = `A`, `Backspace` = `X`) y retorno inmediato a conducción al cerrar | Verificado | Comprobado en vivo en `InGameBackground.fng` (Pausa), `WorldMapMain.fng` (Mapa) y SMS de Cingular; 0 parpadeos y cierre limpio con `Esc`. |
| **Carrera rápida y botón Y (#42)** | Navegación a carrera rápida, carga en 1080p @ 60 FPS, conducción asistida por IA y entrada del botón `Y` (`C` en teclado) + Pausa/Reanudar | Verificado (automatizado) | `M5.2` aprobado (`vk=True`, `y_input=True`, 0 errores fatales). Serie completa de desafíos pendiente de pasada manual. |
| **Audio y vídeo (WMV3 + XMA + SDL3)** | Decodificación WMV3 por FFmpeg (`0` fotogramas rechazados, desviación `Y max = 0`), servidor de audio XMA (`0x00000000`), flujo SDL3 sin cortes (`0` tramas de silencio por falta de datos) | Verificado | Comprobado en `M5.1` y `M5.2` durante logos, cinemáticas de arranque, menús y conducción en ciudad. |
| **Controles y accesibilidad (teclado + mando)** | Separación limpia menú/conducción sin teclas heredadas mezcladas, soporte de `XInputGetKeystroke` para diálogos Xbox 360, coexistencia teclado + mando y navegación en lanzador | Verificado (teclado + mando virtual) | Mando físico dual para pantalla dividida y volante con pedales pendientes de verificación en hardware físico. |
| **Aislamiento sin red** | Auditoría por proceso de conexiones TCP y endpoints UDP durante arranque y juego | Verificado | `M5.3` aprobado: `0` conexiones TCP y `0` sockets UDP abiertos por el juego. |
| **Persecuciones y Garaje/Personalización** | Motor gráfico y renderizado de vehículos/ciudad en modo libre | Parcial (pendiente prueba manual extensa) | Subida de niveles de búsqueda, incautación, tiendas y personalización profunda pendientes de registro en pasada continua de campaña. |
| **Pantalla dividida (2 jugadores)** | Enumeración multimando en `InputSystem` | Pendiente de prueba física | Requiere 2 mandos físicos conectados simultáneamente para validar incorporación P2, revancha y desconexión/reconexión. |

## Cómo repetir la verificación automatizada

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/test_m5_coverage.ps1
```

Los informes detallados y logs completos se escriben únicamente fuera del repositorio (en la carpeta local de logs).
