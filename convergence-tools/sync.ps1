# Sincroniza el fork con upstream/master y recompila el baseline.
# Uso: .\convergence-tools\sync.ps1 [-Push] [-SkipBuild]
param(
    [switch]$Push,
    [switch]$SkipBuild
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot

function Invoke-Git([string[]]$GitArgs) {
    Write-Host "> git $($GitArgs -join ' ')"
    & git -C $repo @GitArgs
    if ($LASTEXITCODE -ne 0) { throw "git $($GitArgs -join ' ') fallo ($LASTEXITCODE)" }
}

$dirty = & git -C $repo status --porcelain
if ($dirty) { throw "Hay cambios sin commitear en el fork; limpia antes de sincronizar." }

Invoke-Git @('fetch', 'upstream')
Invoke-Git @('checkout', 'master')
Invoke-Git @('merge', '--ff-only', 'upstream/master')

$upTag = (& git -C $repo describe --tags --abbrev=0 upstream/master).Trim()
$tag = "baseline-$upTag"
if (-not (& git -C $repo tag --list $tag)) {
    Invoke-Git @('tag', $tag)
    Write-Host "Tag creado: $tag"
}

Invoke-Git @('checkout', 'convergence')
Invoke-Git @('rebase', 'master')

if ($Push) {
    Invoke-Git @('push', 'origin', 'master')
    Invoke-Git @('push', '--force-with-lease', 'origin', 'convergence')
}

if (-not $SkipBuild) {
    $posix = '/' + $repo.Substring(0, 1).ToLower() + $repo.Substring(2).Replace('\', '/')
    $cmd = "cd `"$posix`" && make gen GAME=game/data && make -j4 GAME=game/data"
    Write-Host "> MSYS2 UCRT64: $cmd"
    $env:MSYSTEM = 'UCRT64'
    & 'C:\msys64\usr\bin\bash.exe' -lc $cmd
    if ($LASTEXITCODE -ne 0) { throw "El build fallo ($LASTEXITCODE)" }
}

Write-Host "`nSync listo. Verifica con: .\convergence-tools\launch.ps1"
