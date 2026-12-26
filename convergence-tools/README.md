# Herramientas de Convergence (fuera del árbol de upstream)

Scripts propios del fork, en una carpeta que `upstream/master` nunca toca. No modifican `Makefile` ni `runtime/`, así que no añaden conflictos al sincronizar.

- `.\convergence-tools\launch.ps1` — arranca `build\mhgurecomp.exe` con `MHGU_HOME=<repo>\run` y `MHGU_SAVE_DIR=<repo>\run\save` (ni la instalación ni los saves reales se tocan). `-Profile dev` deja los logs en vivo en la consola; `-Profile clean` (por defecto) lanza aisladamente y muestra las últimas líneas de `run\log.txt` (`-Tail 15`).
- `.\convergence-tools\sync.ps1` — `fetch upstream` → `merge --ff-only` en `master` → tag `baseline-<versión>` → `rebase master` en `convergence` → `make gen` + `make -j4`. Opciones: `-Push` (actualiza `origin`) y `-SkipBuild`. Se detiene si hay cambios sin commitear o si el merge/rebase tiene conflictos (no reescribe nada a ciegas).

Requiere MSYS2 en `C:\msys64` y la unión `game\data` (ver `CONVERGENCE.md`).
