@echo off
rem =============================================================================
rem  Longshot ROMFS optimiser - drop the top mip of every texture.
rem
rem  Cuts texture memory by about 70%% a pass (measured here: the market's
rem  textures went 1,610 MB -> 191 MB of VRAM over three passes, and the game's
rem  resident RAM then fitted under 5 GB with HOS_WS_CAP_MB).
rem
rem  You supply YOUR OWN extracted romfs; it must contain Pack\ZsDic.pack.zs,
rem  which comes with your own dump. Nothing here contains game data.
rem
rem  usage:  Optimise.bat "D:\path\to\your\romfs" [out folder] [passes]
rem =============================================================================
setlocal enabledelayedexpansion
if "%~1"=="" (
  echo usage: Optimise.bat "D:\path\to\your\romfs" [out folder] [passes]
  echo.
  echo Extract your romfs first, e.g.:
  echo     longshot-builder extract-romfs --game your.nup --out D:\romfs
  exit /b 1
)
set "ROMFS=%~1"
set "OUT=%~2"
if "%OUT%"=="" set "OUT=%~dp0romfs-optimised"
set "PASSES=%~3"
if "%PASSES%"=="" set "PASSES=1"

if not exist "%ROMFS%\Pack\ZsDic.pack.zs" (
  echo Longshot: %ROMFS%\Pack\ZsDic.pack.zs not found.
  echo That file comes from your own dump; point this at your extracted romfs.
  exit /b 1
)

set "ROMFS_ROOT=%ROMFS%"
set "SRC=%ROMFS%"
for /l %%P in (1,1,%PASSES%) do (
  echo === pass %%P of %PASSES% ===
  python "%~dp0..\romfs-optimise\bntx_mipdrop_batch.py" "!SRC!" "%OUT%.pass%%P" --jobs 8
  set "SRC=%OUT%.pass%%P"
)
echo.
echo Optimised romfs: %OUT%.pass%PASSES%
echo Point the launcher/game at that folder instead of your original romfs.
endlocal
