# Test a longshot-builder.exe the way a console (or a player's PC) will start it: it must be self-contained (no
# libc++.dll / libunwind.dll import, which neither a console nor a player's PC has), and it must actually run.
#
#     powershell -ExecutionPolicy Bypass -File scripts\ci\check-builder.ps1 -Builder build-windows\longshot-builder.exe
#
# 0 = the builder is self-contained and starts. Non-zero = it is not (a console would fail with 0xC0000135).
param([Parameter(Mandatory = $true)][string]$Builder)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path $Builder)) { throw "no builder at $Builder" }
$Builder = (Resolve-Path $Builder).Path
$RepoRoot = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent

# 1. The import check: longshot_builder.py check reads the program's own headers even with the pack appended, and
#    names any imported DLL that is not part of Windows (libc++.dll, libunwind.dll) as unusable.
python -I (Join-Path $RepoRoot 'scripts\longshot_builder.py') check $Builder
if ($LASTEXITCODE) { throw "the builder is not self-contained: $Builder imports a C++ runtime DLL" }

# 2. The start check: a process that fails to start (a missing DLL) is not caught by the exit code of `&`, which
#    raises instead, so a builder that cannot load fails here rather than on a console.
& $Builder --version 2>&1 | Out-Null
if ($LASTEXITCODE -ne 0) { throw "the builder did not run (--version exited $LASTEXITCODE)" }

Write-Host "builder ok: $Builder is self-contained and starts"
