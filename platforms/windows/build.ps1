$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
Push-Location $root
try {
    $buildRoot = Join-Path $root 'build/windows'
    $build = Join-Path $buildRoot 'cmake'
    cmake -S platforms/windows -B $build -A x64
    cmake --build $build --config Release
    $stage = Join-Path $buildRoot 'package'
    New-Item -ItemType Directory -Force $stage, 'dist/windows' | Out-Null
    Copy-Item (Join-Path $build 'Release/RasmKey.dll') $stage
    Copy-Item platforms/windows/install.ps1, LICENSE $stage
    Copy-Item simulator/index.html (Join-Path $stage 'simulator.html')
    Copy-Item simulator/rasmkeysim.cmd $stage
    Compress-Archive -Path "$stage/*" -DestinationPath 'dist/windows/RasmKey-Windows-x64.zip' -Force
} finally {
    Pop-Location
}
