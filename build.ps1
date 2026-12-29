$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$BuildDir = Join-Path $Root "build"
$OutDll = Join-Path $BuildDir "LH_CustomCard.dll"
$SrcFiles = @(
    (Join-Path $Root "src\main.cpp"),
    (Join-Path $Root "src\card_registry.cpp"),
    (Join-Path $Root "src\enemy_registry.cpp"),
    (Join-Path $Root "src\tile_mechanics.cpp"),
    (Join-Path $Root "src\deck_menu.cpp"),
    (Join-Path $Root "src\encyclopedia.cpp"),
    (Join-Path $Root "src\dialogue.cpp"),
    (Join-Path $Root "src\hooks.cpp"),
    (Join-Path $Root "src\sprite_gen.cpp")
)

New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null

$Zig = Get-Command zig -ErrorAction SilentlyContinue
if (-not $Zig) {
    $Fallback = Join-Path $env:LOCALAPPDATA "Programs\zig\zig.exe"
    if (Test-Path $Fallback) { $ZigExe = $Fallback } else { throw "zig not found" }
} else {
    $ZigExe = $Zig.Source
}

Write-Host "Building $OutDll using $ZigExe..."
& $ZigExe c++ -target x86-windows-gnu -shared -O2 -std=c++20 -o $OutDll @SrcFiles -lgdi32
if ($LASTEXITCODE -ne 0) {
    throw "Build failed with exit code $LASTEXITCODE"
}

Write-Host "Build succeeded: $OutDll ($((Get-Item $OutDll).Length) bytes)"
