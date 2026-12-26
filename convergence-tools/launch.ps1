# Lanza el build del fork con entorno aislado: no toca la instalacion ni los saves reales.
# Uso: .\convergence-tools\launch.ps1 [-Profile clean|dev] [-Tail 0]
param(
    [ValidateSet('clean', 'dev')]
    [string]$Profile = 'clean',
    [int]$Tail = 15
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $repo 'build\mhgurecomp.exe'
$homeDir = Join-Path $repo 'run'
$save = Join-Path $homeDir 'save'

if (-not (Test-Path $exe)) {
    throw "No existe $exe. Compila primero desde UCRT64: make gen GAME=game/data ; make -j4 GAME=game/data"
}

New-Item -ItemType Directory -Force -Path $save | Out-Null
$env:MHGU_HOME = $homeDir
$env:MHGU_SAVE_DIR = $save

Write-Host "MHGU_HOME   = $homeDir"
Write-Host "MHGU_SAVE_DIR = $save"
Write-Host "Perfil      = $Profile"

if ($Profile -eq 'dev') {
    # Logs en vivo en la consola (y en run\log.txt si no hay consola propia)
    & $exe
    exit $LASTEXITCODE
}

$p = Start-Process -FilePath $exe -WorkingDirectory (Join-Path $repo 'build') -PassThru -Wait
$log = Join-Path $homeDir 'log.txt'
if ($Tail -gt 0 -and (Test-Path $log)) {
    Write-Host "`n--- cola de run\log.txt ---"
    Get-Content $log -Tail $Tail
}
exit $p.ExitCode
