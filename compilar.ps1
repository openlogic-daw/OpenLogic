<#
.SYNOPSIS
  Compila OpenLogic (Ardour 9.11 modificado) en Windows.
.DESCRIPTION
  La primera vez instala MSYS2 y las bibliotecas, configura y compila todo.
  Después solo recompila lo que cambió. El programa queda en .\OpenLogic\bin\OpenLogic.exe
.EXAMPLE
  .\compilar.ps1            Compila lo que haya cambiado
  .\compilar.ps1 -Abrir     Compila y abre el programa
  .\compilar.ps1 -Limpio    Borra ardour\build y compila desde cero
#>
param(
  [switch]$Abrir,
  [switch]$Limpio,
  [switch]$Configurar,
  [int]$Tareas = [Environment]::ProcessorCount,
  [string]$Msys = 'D:\msys64'
)
$ErrorActionPreference = 'Stop'
$raiz = $PSScriptRoot
$bash = Join-Path $Msys 'usr\bin\bash.exe'
$build = Join-Path $raiz 'ardour\build'

if (-not (Test-Path (Join-Path $raiz 'ardour\wscript'))) { throw 'Falta el código en la carpeta ardour.' }
$exe = Join-Path $raiz 'OpenLogic\bin\OpenLogic.exe'
$abierto = Get-Process OpenLogic -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }
if ($abierto) { throw 'OpenLogic está abierto. Guarda, ciérralo y vuelve a compilar.' }

if (-not (Test-Path $bash)) {
  Write-Host "Instalando MSYS2 en $Msys..."
  winget install --id MSYS2.MSYS2 -e --location $Msys --accept-package-agreements --accept-source-agreements
  if (-not (Test-Path $bash)) { throw "MSYS2 no quedó en $Msys." }
}

# Unidad virtual: varias reglas de Ardour fallan si la ruta tiene espacios
$unidad = $null; $creada = $false
foreach ($l in (subst)) {
  if ($l -match '^([A-Z]:)\\: => (.+)$' -and $Matches[2].TrimEnd('\') -eq $raiz) { $unidad = $Matches[1] }
}
if (-not $unidad) {
  # La letra queda guardada en la configuración, así que se prefiere siempre O:
  $unidad = 'O:'
  if (Test-Path "$unidad\") { throw 'La unidad O: ya está en uso por otra cosa; libérala para compilar.' }
  subst $unidad $raiz
  if ($LASTEXITCODE) { throw 'No se pudo crear la unidad O:.' }
  $creada = $true
}
$letra = $unidad.Substring(0, 1).ToLower()

function Invoke-Paso([string]$paso, [string]$texto) {
  Write-Host "`n== $texto" -ForegroundColor Cyan
  & $bash -lc "/$letra/herramientas/compilar.sh $paso $Tareas"
  if ($LASTEXITCODE) { throw "Falló el paso: $texto" }
}

$antes = @{ MSYSTEM = $env:MSYSTEM; CHERE_INVOKING = $env:CHERE_INVOKING; MSYS2_PATH_TYPE = $env:MSYS2_PATH_TYPE }
$reloj = [Diagnostics.Stopwatch]::StartNew()
try {
  # Por debajo de lo normal: usa toda la CPU libre sin entorpecer el resto (los procesos hijos la heredan)
  $propio = Get-Process -Id $PID; $prioridad = $propio.PriorityClass; $propio.PriorityClass = 'BelowNormal'
  $env:MSYSTEM = 'UCRT64'; $env:CHERE_INVOKING = '1'; $env:MSYS2_PATH_TYPE = 'strict'
  if ($Limpio -and (Test-Path $build)) { Remove-Item -Recurse -Force $build }
  $listo = Test-Path (Join-Path $build 'c4che\_cache.py')
  if (-not $listo -or $Configurar) {
    Invoke-Paso 'deps' 'Bibliotecas'
    Invoke-Paso 'configurar' 'Configuración'
  }
  Invoke-Paso 'compilar' 'Compilación'
  Invoke-Paso 'reunir' 'Preparar la carpeta del programa'
} finally {
  foreach ($k in $antes.Keys) { [Environment]::SetEnvironmentVariable($k, $antes[$k], 'Process') }
  $propio.PriorityClass = $prioridad
  if ($creada) { subst $unidad /D }
}
# El Finder de WacOS, para abrir y guardar. Con ajustes propios: no toca los de WacOS.
# Sin él se usa la ventana de archivos de Windows.
$wacos = if ($env:WACOS) { $env:WACOS } else { Join-Path ([Environment]::GetFolderPath('Desktop')) 'proyectos claude\interfaz macos\WacOS' }
$finder = Join-Path $wacos 'bin\WacOSFinder.exe'
if (Test-Path $finder) {
  $destino = Join-Path $raiz 'OpenLogic\bin\Finder'
  New-Item -ItemType Directory -Force "$destino\icones", "$destino\config\Shell" | Out-Null
  Copy-Item $finder $destino -Force
  Copy-Item (Join-Path $wacos 'icones\tahoe') "$destino\icones" -Recurse -Force
  "idioma=en`ntema=escuro`ndestaque=azul`naparencia_auto=0`nfinder_gnome=0`nbotones_windows=0" | Set-Content "$destino\config\Shell\ajustes.txt" -Encoding utf8
}
Write-Host ("Listo en {0:hh\:mm\:ss}: {1}" -f $reloj.Elapsed, $exe) -ForegroundColor Green
if ($Abrir) { Start-Process $exe }
