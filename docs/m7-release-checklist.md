# M7 · Entrega, empaquetado público y mantenimiento

Guía reproducible de validación previa a entrega pública para **Most Wanted ReLifted** (Windows 10/11 x64 + Vulkan, edición PAL Europa).

## 1. Pruebas públicas sin ISO (CI / máquina limpia)

Se ejecutan sin necesidad de aportar una ISO, credenciales ni conexión a red:

```powershell
python -B -X utf8 tools/relifted/test_m7_public.py
```

Comprueba automáticamente:
1. Higiene del repositorio (`tools/relifted/check_repo_hygiene.py --working-tree`).
2. Batería de pruebas unitarias de exclusión (`tools/relifted/test_repo_hygiene.py`).
3. Política `.gitignore` sobre 20 patrones sintéticos prohibidos (`.iso`, `.xex`, `generated/`, `.nfsp`, `.dll`, `.exe`, `saves/`, `logs/`, etc.).
4. Reglas de traducción de direcciones PAL Europa (`tools/relifted/prepare_eu_tree.py`).
5. Escritura atómica con manifiesto FNV-1a, detección de corrupción y restauración desde `anterior`.
6. Ausencia de rutas personales o firmas prohibidas en `README.md` y `docs/`.

## 2. Pruebas locales completas (con copia propia del juego)

| Fase | Script local | Cobertura |
|---|---|---|
| **M2 (Sin red)** | `tools/relifted/audit_offline_run.ps1` | 0 consultas DNS, 0 conexiones TCP/UDP |
| **M3 (Guardado y ciclos)** | `tools/relifted/test_m3_cycles_and_save.ps1` | 5 ciclos de arranque/cierre + recarga y respaldo atómico |
| **M4 (Regresiones)** | `tools/relifted/test_m4_regressions.ps1` | #55, #50, #52, #47, #41, #46 y recuperación en modo seguro |
| **M5 (Cobertura local)** | `tools/relifted/test_m5_coverage.ps1` | Carrera, overlays en juego, carrera rápida, botón Y (#42), audio/vídeo y offline |
| **M6 (Rendimiento)** | `tools/relifted/bench_m6_performance.ps1` | 3 pasadas × 720p@30, 1080p@60 y 1440p@60 en ciudad |

## 3. Generación del paquete público (lista blanca)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/build_public_package.ps1
```

- Incluye **únicamente** fuentes redistribuibles, herramientas propias, documentación, licencias (`LICENSE`, `THIRD_PARTY_NOTICES.md`) y controles de higiene.
- Genera `PACKAGE_MANIFEST.json` y `SHA256SUMS.txt` dentro del archivo ZIP, además de su fichero `.sha256` externo.
- **Descomprime y audita automáticamente** el contenido resultante para garantizar que no incluye módulos de juego (`nfsmw_*.dll`), ejecutables (`.exe`), bibliotecas de shaders (`.nfsp`), código generado ni datos del disco.

## 4. Ciclo de instalación, actualización y desinstalación

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/relifted/test_m7_install_lifecycle.ps1
```

Valida sobre un entorno aislado que:
- Las partidas activas y sus copias atómicas sobreviven intactas (SHA-256 idéntico) a una actualización manual de la carpeta del programa.
- La restauración desde la copia `anterior` recupera el estado previo sin errores.
- Desinstalar la carpeta del programa conserva intactas las partidas del usuario en `Documentos\nfsmw`.

## Estado de criterios hacia 1.0

- [x] Compilación limpia PAL Europa desde una única copia local, sin datos privados del juego en Git.
- [x] Preparación, arranque, juego, guardado y cierre con **0 tráfico de red**, sin pagos ni cuentas.
- [x] Regresiones P0/P1/P2 verificadas (M4) y controles de teclado separados menú/conducción con detección de overlays en carrera (SMS, Pausa, Mapa, Blacklist).
- [x] Pruebas públicas sintéticas, generador de paquete con lista blanca y verificación de ciclo de instalación/actualización aprobados (M7).
- [x] Matrices públicas de cobertura (M5) y rendimiento medido en 720p@30, 1080p@60 y 1440p@60 (M6) publicadas.
- [ ] Pasada continua manual completa de la campaña (Blacklist #15→#1 y créditos), sesión de resistencia de 2 horas y verificación en hardware físico AMD/Intel y pantalla dividida con 2 mandos físicos.
