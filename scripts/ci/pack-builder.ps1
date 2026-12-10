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

# (the C and C++ runtimes static, as scripts/longshot_builder.py builds the release: a player's PC has no
# libc++.dll or libunwind.dll to open. The encoded form keeps each flag whole. --allow-multiple-definition: the
# shaderc build also names the C++ stdlib, and the static one is taken.)
$env:CARGO_ENCODED_RUSTFLAGS = @(
    '-C', 'target-feature=+crt-static',
    '-C', 'link-arg=-Wl,--no-insert-timestamp',
    '-C', 'link-arg=-Wl,--allow-multiple-definition',
    '-C', 'link-arg=-l:libc++.a',
    '-C', 'link-arg=-l:libc++abi.a'
) -join ([char]0x1f)
$env:CXXSTDLIB_x86_64_pc_windows_gnullvm = ''

rustup target add $triple
if ($LASTEXITCODE) { throw "rustup target add failed ($LASTEXITCODE)" }

cargo build -p longshot-builder --release --target $triple
if ($LASTEXITCODE) { throw "longshot-builder did not build ($LASTEXITCODE)" }
cargo build -p longshot-packager --release --target $triple
if ($LASTEXITCODE) { throw "longshot-packager did not build ($LASTEXITCODE)" }
# (the game's Rust, if the pack has it the player's build links it and needs no cargo)
cargo build -p longshot-rs --profile game --target $triple
if ($LASTEXITCODE) { throw "the game's Rust did not build ($LASTEXITCODE)" }

# (zstd 1.5.7, the pin: builder/tools/pins.sh's ZSTD_VER)
$zstd = Join-Path $env:RUNNER_TEMP 'zstd'
New-Item -ItemType Directory -Force $zstd | Out-Null
Invoke-WebRequest 'https://github.com/facebook/zstd/releases/download/v1.5.7/zstd-v1.5.7-win64.zip' -OutFile "$zstd\z.zip"
Expand-Archive "$zstd\z.zip" -DestinationPath $zstd -Force
$env:ZSTD = (Get-ChildItem $zstd -Recurse -Filter 'zstd.exe' | Select-Object -First 1).FullName
if (-not $env:ZSTD) { throw 'no zstd.exe in the archive' }

$out = 'release-builder'
New-Item -ItemType Directory -Force $out | Out-Null
$packager = "target\$triple\release\longshot-packager.exe"
$builder = "target\$triple\release\longshot-builder.exe"
$game_rust = "target\$triple\game\liblongshot_rs.a"
if (-not (Test-Path $game_rust)) { throw "no $game_rust" }

& $packager release sources --out "$out\pack.lspak" --version $Tag --root . `
    --add "longshot-rs/prebuilt/windows-x64/liblongshot_rs.a=$game_rust"
if ($LASTEXITCODE) { throw "the pack failed ($LASTEXITCODE)" }
& $packager release attach $builder "$out\pack.lspak" --out "$out\longshot-builder.exe"
if ($LASTEXITCODE) { throw "the attach failed ($LASTEXITCODE)" }

$path = Join-Path $env:GITHUB_WORKSPACE "$out\longshot-builder.exe"
if (-not (Test-Path $path)) { throw "no $path" }
# (the C++ runtime the program opens, beside it: the shaderc build names it, and a player's PC has no copy)
foreach ($dll in 'libc++.dll', 'libunwind.dll') {
    $p = Join-Path $mingw "x86_64-w64-mingw32\bin\$dll"
    if (-not (Test-Path $p)) { $p = Join-Path $mingw "bin\$dll" }
    if (Test-Path $p) {
        # (the real file's bytes: llvm-mingw's bin/ can hold a reparse point, which a release would carry broken)
        [System.IO.File]::WriteAllBytes((Join-Path $env:GITHUB_WORKSPACE "$out\$dll"), [System.IO.File]::ReadAllBytes($p))
        if (-not (Test-Path (Join-Path $env:GITHUB_WORKSPACE "$out\$dll"))) { throw "$dll did not reach the release folder" }
    }
}
# (UTF-8, no BOM: GitHub reads GITHUB_ENV as UTF-8; PowerShell 5.1's Out-File would write UTF-16)
[System.IO.File]::AppendAllText($env:GITHUB_ENV, "BUILDER=$path`n", [System.Text.UTF8Encoding]::new($false))
Write-Host "the release builder: $((Get-Item $path).Length) bytes"
