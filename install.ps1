#Requires -RunAsAdministrator
$ErrorActionPreference = 'Stop'

if ([System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture -ne 'X64' -or
    -not [Environment]::Is64BitProcess) {
    throw 'RasmKey requires x64 Windows and an x64 PowerShell session.'
}

$releaseUrl = 'https://github.com/ukkasyahahmad/rasmkey-cli/releases/latest/download'
$asset = 'RasmKey-Windows-x64.zip'
$workDir = Join-Path ([System.IO.Path]::GetTempPath()) ("rasmkey-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $workDir | Out-Null

try {
    $archive = Join-Path $workDir $asset
    $package = Join-Path $workDir 'package'
    Write-Host "Downloading $asset"
    Invoke-WebRequest -UseBasicParsing -Uri "$releaseUrl/$asset" -OutFile $archive
    Unblock-File -LiteralPath $archive
    Expand-Archive -LiteralPath $archive -DestinationPath $package
    & (Join-Path $package 'install.ps1')
} finally {
    Remove-Item -LiteralPath $workDir -Recurse -Force
}
