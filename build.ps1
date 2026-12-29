# Zig build, for VS use CustomCardMod.sln
$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$BuildDir = Join-Path $Root "build"
$OutDll = Join-Path $BuildDir "LH_CustomCard.dll"
$SrcFiles = @(Join-Path $Root "dllmain.cpp")
$SrcFiles += (Get-ChildItem (Join-Path $Root "src") -Filter *.cpp).FullName
$SrcFiles += (Get-ChildItem (Join-Path $Root "SDK") -Filter *.cpp -Recurse).FullName

New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null

$Zig = Get-Command zig -ErrorAction SilentlyContinue
if (-not $Zig) {
    $Fallback = Join-Path $env:LOCALAPPDATA "Programs\zig\zig.exe"
    if (Test-Path $Fallback) { $ZigExe = $Fallback } else { throw "zig not found" }
} else {
    $ZigExe = $Zig.Source
}

# stdint.h is needed for __int64
Write-Host "Building $OutDll using $ZigExe..."
& $ZigExe c++ -target x86-windows-gnu -shared -O2 -std=c++20 -Wno-nonportable-include-path -Wno-invalid-offsetof -include stdint.h "-I$Root" "-I$Root\SDK" -o $OutDll @SrcFiles -lgdi32 -luser32
if ($LASTEXITCODE -ne 0) {
    throw "Build failed with exit code $LASTEXITCODE"
}

Write-Host "Build succeeded: $OutDll ($((Get-Item $OutDll).Length) bytes)"
