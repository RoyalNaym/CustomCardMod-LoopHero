$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$BuildDir = Join-Path $Root "build"
$OutDll = Join-Path $BuildDir "LH_CustomCard.dll"
$Solution = Join-Path $Root "CustomCardMod.sln"

New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null

$MSBuild = (Get-Command msbuild -ErrorAction SilentlyContinue).Source
if (-not $MSBuild) {
    $VsWhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $VsWhere) {
        $VsPath = & $VsWhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($VsPath) {
            $Candidate = Join-Path $VsPath "MSBuild\Current\Bin\MSBuild.exe"
            if (Test-Path $Candidate) { $MSBuild = $Candidate }
        }
    }
}
if (-not $MSBuild) {
    throw "MSBuild not found. Install Visual Studio with the C++ tools or run from a Developer Command Prompt."
}

Write-Host "Building $OutDll using $MSBuild..."
& $MSBuild $Solution /nologo /m /p:Configuration=Release /p:Platform=x86
if ($LASTEXITCODE -ne 0) {
    throw "Build failed with exit code $LASTEXITCODE"
}
if (-not (Test-Path $OutDll)) {
    throw "Build succeeded but $OutDll was not produced"
}

Write-Host "Build succeeded: $OutDll ($((Get-Item $OutDll).Length) bytes)"
