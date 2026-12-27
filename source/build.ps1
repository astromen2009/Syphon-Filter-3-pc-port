# Syphon Filter 3 PC - Windows build
#
#   powershell -ExecutionPolicy Bypass -File build.ps1 -Disc "D:\SF3\Syphon Filter 3 (USA).cue" `
#       -LlvmMingw D:\tools\llvm-mingw -Sdl2 D:\tools\SDL2-2.30.9 -OpenAL D:\tools\openal-soft-1.24.3-bin [-Only game|multiplayer|editor] [-NoPGO] [-Clean]
#
# -Disc       your USA disc (.cue, .bin or SCUS_946.40). Only the first time: the game code is translated to C from it (decomp\c\auto).
# -LlvmMingw  https://github.com/mstorsjo/llvm-mingw (ucrt-x86_64)
# -Sdl2       https://github.com/libsdl-org/SDL/releases (SDL2-devel-*-mingw)
# -OpenAL     https://openal-soft.org (Windows binaries)
# Python 3 must be in the PATH. The result goes to build\out.
param([string]$Disc, [Parameter(Mandatory)][string]$LlvmMingw, [Parameter(Mandatory)][string]$Sdl2, [string]$OpenAL,
      [ValidateSet('all', 'game', 'multiplayer', 'editor')][string]$Only = 'all', [switch]$NoPGO, [switch]$Clean)
$ErrorActionPreference = 'Stop'
$S = $PSScriptRoot; $B = "$S\build"; $OBJ = "$B\obj"; $OUT = "$B\out"; $GEN = "$B\gen"
$BIN = (Resolve-Path "$LlvmMingw\bin").Path; $env:PATH = "$BIN;$env:PATH"
$SDLD = if (Test-Path "$Sdl2\x86_64-w64-mingw32") { (Resolve-Path "$Sdl2\x86_64-w64-mingw32").Path } else { (Resolve-Path $Sdl2).Path }
$CC = "$BIN\x86_64-w64-mingw32-clang.exe"; $CXX = "$BIN\x86_64-w64-mingw32-clang++.exe"; $RC = "$BIN\x86_64-w64-mingw32-windres.exe"
$P = "$S\third_party\PsyCross"; $IMG = "$S\third_party\imgui"; $D = "$S\decomp"
$juego = $Only -ne 'editor'; $edit = $Only -in 'all', 'editor'
if ($juego -and -not $OpenAL) { throw '-OpenAL is needed to build the game' }
if ($Clean -and (Test-Path $B)) { Remove-Item -Recurse -Force $B }
New-Item -ItemType Directory -Force $OBJ, $OUT, $GEN | Out-Null

function Q($s) { '"' + $s + '"' }
function Nuevo($o, [string[]]$de) {
  if (-not (Test-Path $o)) { return $false }
  $t = (Get-Item $o).LastWriteTime
  foreach ($f in $de) { if ((Get-Item $f).LastWriteTime -gt $t) { return $false } }
  return $true
}
function Compilar($tareas) {
  $vivos = @(); $fallos = 0
  foreach ($t in $tareas) {
    while (@($vivos | Where-Object { -not $_.p.HasExited }).Count -ge [Environment]::ProcessorCount) { Start-Sleep -Milliseconds 100 }
    $p = Start-Process -FilePath $t.exe -ArgumentList $t.args -NoNewWindow -PassThru -RedirectStandardError "$($t.obj).err"
    $null = $p.Handle; $vivos += @{ p = $p; t = $t }
  }
  foreach ($v in $vivos) {
    $v.p.WaitForExit()
    if ($v.p.ExitCode -ne 0) { $fallos++; Write-Host "FAILED $($v.t.obj)"; Get-Content "$($v.t.obj).err" | Select-String 'error' | Select-Object -First 5 | ForEach-Object { Write-Host "  $_" } }
  }
  if ($fallos) { throw "$fallos file(s) failed" }
}
function Enlazar($nombre, $lista) {
  $rsp = "$OBJ\$nombre.rsp"; [IO.File]::WriteAllText($rsp, ((@('-mwindows', '-s', '-o', (Q "$OUT\$nombre")) + $lista) -join "`n").Replace('\', '/'))
  & $CXX "@$rsp"; if ($LASTEXITCODE) { throw "link failed: $nombre" }
  Write-Host "$OUT\$nombre"
}
function Recurso($carpeta, $rcf, $o) { Push-Location $carpeta; & $RC $rcf -O coff -o $o; $e = $LASTEXITCODE; Pop-Location; if ($e) { throw "windres failed: $rcf" } }

$MAPA = @("-ffile-prefix-map=$(Q "$S\=")")
$SDLI = "$SDLD\include"
$FIN = @('-static-libgcc', '-static-libstdc++', '-Wl,-Bstatic', '-lc++', '-lunwind', '-lwinpthread', '-Wl,-Bdynamic')

if ($juego) {
  # 1. the game code, translated from the user's disc
  if ($Disc) { & python "$D\herramientas\generar.py" $Disc; if ($LASTEXITCODE) { throw 'generar.py failed' } }
  if (-not (Test-Path "$D\c\auto\rc_tabla.c")) { throw 'First build: -Disc "path to your USA disc .cue" is needed' }
  if (-not (Nuevo "$GEN\recursos_blob.inc" @("$S\data\recursos.bin"))) { & python "$S\tools\recursos.py" inc "$S\data\recursos.bin" "$GEN\recursos_blob.inc"; if ($LASTEXITCODE) { throw 'recursos.py failed' } }

  # 2. PsyCross
  $OALI = "$((Resolve-Path $OpenAL).Path)\include"; $oP = @(); $cola = @(); New-Item -ItemType Directory -Force "$OBJ\psycross" | Out-Null
  $pf = @("$P\src\render\glad.c", "$P\src\util\timer.c", "$P\src\render\PsyX_render.cpp", "$P\src\util\crash_handler.cpp", "$P\src\PsyX_main.cpp") + (Get-ChildItem "$P\src\psx\*.C").FullName +
        (Get-ChildItem "$P\src\audio\*.cpp", "$P\src\gpu\*.cpp", "$P\src\gte\*.cpp", "$P\src\pad\*.cpp").FullName
  foreach ($f in $pf) {
    $o = "$OBJ\psycross\$([IO.Path]::GetFileName($f)).o"; $oP += $o
    if (Nuevo $o @($f)) { continue }
    if ($f -match '\.[cC]$') { $exe = $CC; $a = @('-x', 'c', '-std=c2x', '-include', (Q "$P\fwd.h")) } else { $exe = $CXX; $a = @('-std=c++20'); if ($f -like '*PsyX_main.cpp') { $a += @('-include', 'windows.h') } }
    $cola += @{ exe = $exe; obj = $o; args = $a + $MAPA + @('-w', '-O2', '-g0', "-I$(Q "$P\include")", "-I$(Q "$P\include\psx")", "-I$(Q "$P\src")", "-I$(Q $SDLI)", "-I$(Q "$SDLI\SDL2")", "-I$(Q $OALI)", "-I$(Q "$OALI\AL")", '-c', (Q $f), '-o', (Q $o)) }
  }

  # 3. emulation, disc and formats; translated game code
  $FL = $MAPA + @('-flto', '-std=c++23', '-O2', '-w', "-I$(Q $GEN)", "-I$(Q "$S\include")", "-I$(Q "$S\apps\sf3_nativo")", "-I$(Q "$D\c")", "-I$(Q "$P\include")", "-I$(Q "$P\include\psx")", "-I$(Q $SDLI)", "-I$(Q "$SDLI\SDL2")", "-I$(Q $OALI)")
  if (-not $NoPGO) { $FL = @("-fprofile-instr-use=$(Q "$S\pgo\sf3.profdata")", '-Wno-profile-instr-unprofiled', '-Wno-profile-instr-out-of-date') + $FL }
  $oN = @()
  foreach ($k in 'core', 'disc', 'psx', 'assets') {
    foreach ($f in (Get-ChildItem "$S\src\$k\*.cpp").FullName) {
      $o = "$OBJ\$([IO.Path]::GetFileName($f)).o"; $oN += $o
      if (-not (Nuevo $o @($f, "$S\include\sf\psx\r3000_runtime.hpp"))) { $cola += @{ exe = $CXX; obj = $o; args = $FL + @('-c', (Q $f), '-o', (Q $o)) } }
    }
  }
  foreach ($f in (Get-ChildItem "$D\c\auto\rc_*.c", "$D\c\manual\rc_*.c").FullName) {
    $o = "$OBJ\$([IO.Path]::GetFileName($f)).o"; $oN += $o
    if (-not (Nuevo $o @($f, "$D\c\auto\rc.h", "$D\c\sf3.h", "$D\c\modo.h"))) { $cola += @{ exe = $CXX; obj = $o; args = $MAPA + @('-std=c++23', '-O1', '-w', '-x', 'c++', "-I$(Q "$D\c")", '-c', (Q $f), '-o', (Q $o)) } }
  }
  if ($cola.Count) { Write-Host "Compiling $($cola.Count) files..."; Compilar $cola }
  # PsyCross goes in as a library: only the parts that are used are linked (its OpenAL sound is not, so OpenAL32.dll is not needed to play)
  $lib = "$OBJ\libpsycross.a"; if (Test-Path $lib) { Remove-Item $lib }
  & "$BIN\llvm-ar.exe" rcs $lib $oP; if ($LASTEXITCODE) { throw 'llvm-ar failed' }

  # 4. main.cpp (one translation unit, several minutes) and link
  $LIBS = @("-L$(Q "$SDLD\lib")", '-lmingw32', '-lSDL2main', '-lSDL2', "-L$(Q "$((Resolve-Path $OpenAL).Path)\libs\Win64")", '-lOpenAL32', '-lopengl32', '-lwinmm', '-lgdi32', '-luser32', '-lshell32', '-lcomctl32', '-lcomdlg32', '-ldbghelp') + $FIN
  $que = @(); if ($Only -in 'all', 'game') { $que += , @('sf3_nativo', @()) }; if ($Only -in 'all', 'multiplayer') { $que += , @('sf3_multijugador', @('-DSF3_MULTIJUGADOR')) }
  $dep = (Get-ChildItem "$S\apps\sf3_nativo", "$S\include" -Recurse -File).FullName + "$GEN\recursos_blob.inc"
  $cola = @(); foreach ($q in $que) { if (Nuevo "$OBJ\$($q[0]).o" $dep) { continue }; $cola += @{ exe = $CXX; obj = "$OBJ\$($q[0]).o"; args = $FL + $q[1] + @('-c', (Q "$S\apps\sf3_nativo\main.cpp"), '-o', (Q "$OBJ\$($q[0]).o")) } }
  if ($cola.Count) { Write-Host 'Compiling main.cpp (several minutes)...'; Compilar $cola }
  foreach ($q in $que) {
    Recurso "$S\apps\sf3_nativo" "$($q[0]).rc" "$OBJ\$($q[0])_res.o"
    Enlazar "$($q[0]).exe" (@('-flto', (Q "$OBJ\$($q[0]).o"), (Q "$OBJ\$($q[0])_res.o")) + (($oN + $lib) | ForEach-Object { Q $_ }) + $LIBS + $(if ($q[1].Count) { '-lws2_32' }))
  }
}

if ($edit) {
  $E = "$S\apps\sf3_editor"; $cola = @(); $oE = @(); New-Item -ItemType Directory -Force "$OBJ\editor" | Out-Null
  $FE = $MAPA + @('-O2', '-w', "-I$(Q "$S\include")", "-I$(Q "$P\include\PsyX\common")", "-I$(Q "$P\include")", "-I$(Q $IMG)", "-I$(Q $SDLI)", "-I$(Q "$SDLI\SDL2")")
  foreach ($f in (Get-ChildItem "$S\src\core\*.cpp", "$S\src\disc\*.cpp", "$S\src\assets\*.cpp", "$IMG\*.cpp").FullName + "$P\src\render\glad.c" + "$E\main.cpp") {
    $o = "$OBJ\editor\$([IO.Path]::GetFileName($f)).o"; $oE += $o; $c = $f -like '*.c'
    if (-not (Nuevo $o (@($f) + $(if ($f -like '*main.cpp') { (Get-ChildItem "$E\*.hpp").FullName })))) { $cola += @{ exe = $(if ($c) { $CC } else { $CXX }); obj = $o; args = @(if (-not $c) { '-std=c++23' }) + $FE + @('-c', (Q $f), '-o', (Q $o)) } }
  }
  if ($cola.Count) { Write-Host "Editor: compiling $($cola.Count) files..."; Compilar $cola }
  Recurso $E 'sf3_editor.rc' "$OBJ\editor\res.o"
  Enlazar 'sf3_editor.exe' (($oE | ForEach-Object { Q $_ }) + @((Q "$OBJ\editor\res.o"), "-L$(Q "$SDLD\lib")", '-lmingw32', '-lSDL2main', '-lSDL2', '-lopengl32', '-lwinmm', '-lgdi32', '-luser32', '-lshell32', '-limm32', '-lole32') + $FIN)
}
Copy-Item "$SDLD\bin\SDL2.dll" $OUT -Force
