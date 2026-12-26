# MHGU Convergence — notas del fork

Fork de [MHGURecomp](https://github.com/morerokk/MHGURecomp) para MHGU Convergence (ADR-024 y ADR-025 en el vault). **Exclusivo de PC**: todo el contenido se implementa directamente aquí (`runtime/`, `runtime/hle/`, `runtime/nvn/`, datos `romfs`), sin capa compartida con Forge ni soporte para emulador/Switch.

## Rol de este repo

- **Motor/port:** base para cambios que no caben en un plugin Forge (rehacer la UI del juego a nivel motor/renderer, capacidades nuevas del port, fixes o extensiones del runtime).
- **Rama de trabajo:** `convergence`. `master` se mantiene limpia, sincronizada con `upstream/master` (`morerokk/MHGURecomp`), para fusionar actualizaciones sin conflictos. Baseline actual: `0.24.2` (`682d7db`, tag `baseline-0.24.2`).
- **Relación con los otros repos:**
  - `../MHGU_Convergence/` — vault: diseño, Roadmap, Backlog y ADRs.
  - `../MHGU_Convergence_Code/` — prototipo de plugin Forge (referencia / banco de pruebas).
  - El proyecto de Ghidra (`D:\Tools\ghidra_projects\MHGU_140`) y sus hallazgos se reutilizan aquí directamente.

## Remotes

- `origin`: `https://github.com/VixxOMG/MHGURecomp` (fork propio)
- `upstream`: `https://github.com/morerokk/MHGURecomp` (base)

## Build limpio (Windows)

Ver `README.md` → "Building from source". Resumen:

1. Instalar MSYS2 en `C:\msys64` y, en **UCRT64**, instalar las dependencias del README.
2. Entorno Python del repo: `py -3 -m venv tools\venv` y `tools\venv\Scripts\pip install -r tools\requirements.txt`.
3. El Makefile no tolera espacios en `GAME`: hay una unión NTFS `game\data` → `D:\Games\Monster Hunter\MHGU\Windows-MHGURecomp\data` (`game/` ignorada por git). Desde UCRT64 en la raíz del repo:
   - `make gen GAME=game/data`
   - `make -j4 GAME=game/data`
4. Probar `build/mhgurecomp.exe` aislado del juego instalado y de los saves reales:
   - `MHGU_HOME=<repo>\run` (ini, `log.txt`, mods y cachés en `run\`, sin ensuciar `build\`)
   - `MHGU_SAVE_DIR=<repo>\run\save` (saves y backups del smoke test, sin tocar `%APPDATA%\MHGURecomp`)
   - No existe `run-game.bat` en esta versión del upstream: se configuran esas variables de entorno.

`build/`, `obj/`, `generated/`, `third_party/` y `tools/venv/` son artefactos locales; no versionarlos.
