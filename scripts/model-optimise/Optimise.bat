@echo off
rem Reduce every BFRES model in an extracted romfs: drop the levels of detail the game uses far away
rem (and optionally weld vertices), validated, re-compressed with the game's own zstd dictionaries.
rem
rem   Optimise.bat "D:\path\to\your\romfs" "D:\path\to\optimised" [--keep-lods N] [--cell UNITS]
rem
rem The output folder holds only the models that changed: overlay it on a copy of the romfs.
setlocal
if "%~1"=="" goto usage
if "%~2"=="" goto usage
python -I "%~dp0optimise_romfs.py" "%~1" "%~2" %3 %4 %5 %6 %7 %8 %9
exit /b %errorlevel%

:usage
echo usage: Optimise.bat "romfs-dir" "out-dir" [--keep-lods N] [--cell UNITS] [--only TEXT] [--jobs N]
echo   keep-lods 5 (the default) keeps the 5 highest-detail levels of detail of each shape.
echo   cell is a lossy vertex weld distance in model units; leave it out for no quality cost.
exit /b 2
