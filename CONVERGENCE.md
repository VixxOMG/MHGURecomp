# MHGU Convergence — notas del fork

Fork de [MHGURecomp](https://github.com/morerokk/MHGURecomp) para MHGU Convergence (ADR-024 en el vault).

## Rol de este repo

- **Motor/port:** base para cambios que no caben en un plugin Forge (rehacer la UI del juego a nivel motor/renderer, capacidades nuevas del port, fixes o extensiones del runtime).
- **Rama de trabajo:** `convergence`. `main` se mantiene limpia, sincronizada con `upstream` (`morerokk/MHGURecomp`), para fusionar actualizaciones sin conflictos.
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
3. Desde UCRT64, con los archivos del juego 1.4.0 en `D:\Games\Monster Hunter\MHGU\Windows-MHGURecomp\data`:
   - `make gen GAME=/d/Games/Monster\ Hunter/MHGU/Windows-MHGURecomp/data`
   - `make -j4 GAME=/d/Games/Monster\ Hunter/MHGU/Windows-MHGURecomp/data`
4. Probar `build/mhgurecomp.exe` (o `run-game.bat`) antes de cualquier cambio.

`build/`, `obj/`, `generated/`, `third_party/` y `tools/venv/` son artefactos locales; no versionarlos.
