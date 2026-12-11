# Builds the longshot-builder a release ships: the linked program, then the tree and the game's Rust appended as its
# pack (build-driver's sources format, longshot-packager's `sources` + `attach`), so the program carries what it builds
# from and a player needs no checkout. The zstd the pack's members are compressed with is the pin (builder/tools/pins.sh).
#
#     powershell -File scripts\ci\pack-builder.ps1 <tag>
#
# Leaves the release's longshot-builder.exe under release-builder\, and writes BUILDER=<its path> into GITHUB_ENV.
param([Parameter(Mandatory = $true)][string]$Tag)
$ErrorActionPreference = 'Stop'
$mingw = $env:LONGSHOT_MINGW
if (-not $mingw) { throw 'LONGSHOT_MINGW is not set' }
$env:PATH = "$mingw\bin;$env:PATH"
$triple = 'x86_64-pc-windows-gnullvm'

# (zstd 1.5.7, the pin: builder/tools/pins.sh's ZSTD_VER. The canonical build unpacks tools.lock's .tar.zst archives
# with it, so it must be on PATH before that runs.)
$zstd = Join-Path $env:RUNNER_TEMP 'zstd'
New-Item -ItemType Directory -Force $zstd | Out-Null
Invoke-WebRequest 'https://github.com/facebook/zstd/releases/download/v1.5.7/zstd-v1.5.7-win64.zip' -OutFile "$zstd\z.zip"
Expand-Archive "$zstd\z.zip" -DestinationPath $zstd -Force
$zstdExe = (Get-ChildItem $zstd -Recurse -Filter 'zstd.exe' | Select-Object -First 1).FullName
if (-not $zstdExe) { throw 'no zstd.exe in the archive' }
$env:PATH = "$(Split-Path $zstdExe);$env:PATH"

rustup target add $triple
if ($LASTEXITCODE) { throw "rustup target add failed ($LASTEXITCODE)" }

$out = 'release-builder'
New-Item -ItemType Directory -Force $out | Out-Null
$builder = "target\$triple\release\longshot-builder.exe"

# (the builder exactly as forgejo's release makes it: scripts/longshot_builder.py, which links the C and C++ runtimes
# static from tools.lock's own toolchain. A `cargo build` with hand-set flags took the shaderc's -lc++ DLL import and
# linked a builder that needs libc++.dll, which a player's PC does not have.)
python -I scripts/longshot_builder.py build --target windows --llvm-mingw $mingw --out $builder
if ($LASTEXITCODE) { throw "longshot_builder.py build failed ($LASTEXITCODE)" }
if (-not (Test-Path $builder)) { throw "no $builder after longshot_builder.py build" }

cargo build -p longshot-packager --release --target $triple
if ($LASTEXITCODE) { throw "longshot-packager did not build ($LASTEXITCODE)" }
# (the game's Rust, if the pack has it the player's build links it and needs no cargo)
cargo build -p longshot-rs --profile game --target $triple
if ($LASTEXITCODE) { throw "the game's Rust did not build ($LASTEXITCODE)" }

$packager = "target\$triple\release\longshot-packager.exe"
$game_rust = "target\$triple\game\liblongshot_rs.a"
if (-not (Test-Path $game_rust)) { throw "no $game_rust" }

& $packager release sources --out "$out\pack.lspak" --version $Tag --root . `
    --tools "build\longshot-builder-rust" `
    --tool "llvm-mingw=$mingw" `
    --tool "ffmpeg=$env:LONGSHOT_FFMPEG" `
    --add "longshot-rs/prebuilt/windows-x64/liblongshot_rs.a=$game_rust"
if ($LASTEXITCODE) { throw "the pack failed ($LASTEXITCODE)" }
& $packager release attach $builder "$out\pack.lspak" --out "$out\longshot-builder.exe"
if ($LASTEXITCODE) { throw "the attach failed ($LASTEXITCODE)" }

$path = Join-Path $env:GITHUB_WORKSPACE "$out\longshot-builder.exe"
if (-not (Test-Path $path)) { throw "no $path" }
# (UTF-8, no BOM: GitHub reads GITHUB_ENV as UTF-8; PowerShell 5.1's Out-File would write UTF-16)
[System.IO.File]::AppendAllText($env:GITHUB_ENV, "BUILDER=$path`n", [System.Text.UTF8Encoding]::new($false))
Write-Host "the release builder: $((Get-Item $path).Length) bytes"

# (the canonical build is static, so a release needs no DLLs; copy them only if the builder still imports one, so the
# release keeps working either way)
$dumpbin = Get-ChildItem 'C:\Program Files (x86)\Microsoft Visual Studio' -Recurse -Filter 'dumpbin.exe' -ErrorAction SilentlyContinue |
    Select-Object -First 1 -ExpandProperty FullName
if ($dumpbin) {
    $deps = & $dumpbin /dependents $path 2>&1
    if ($deps -match 'libc\+\+\.dll|libunwind\.dll') {
        Write-Warning 'the builder still imports a C++ runtime DLL; shipping it beside the program'
        foreach ($dll in 'libc++.dll', 'libunwind.dll') {
            $p = Join-Path $mingw "x86_64-w64-mingw32\bin\$dll"
            if (-not (Test-Path $p)) { $p = Join-Path $mingw "bin\$dll" }
            if (Test-Path $p) {
                [System.IO.File]::WriteAllBytes((Join-Path $env:GITHUB_WORKSPACE "$out\$dll"), [System.IO.File]::ReadAllBytes($p))
            }
        }
    } else {
        Write-Host 'the builder is static: no C++ runtime DLL beside it'
    }
}
