$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$archive = Join-Path $root 'dist/windows/RasmKey-Windows-x64.zip'
$stage = Join-Path $root 'build/windows/smoke'
Expand-Archive -Path $archive -DestinationPath $stage -Force
$installer = Join-Path $stage 'install.ps1'
& $installer
try {
    $installDir = Join-Path $env:ProgramFiles 'RasmKey'
    $bin = Join-Path $installDir 'bin'
    if (([Environment]::GetEnvironmentVariable('Path', 'Machine') -split ';') -notcontains $bin) {
        throw 'Installed simulator directory is missing from PATH.'
    }
    if (!(Test-Path -LiteralPath (Join-Path $bin 'rasmkeysim.cmd') -PathType Leaf)) {
        throw 'Installed simulator command is missing.'
    }
    $expected = Get-FileHash (Join-Path $root 'simulator/index.html')
    $installed = Get-FileHash (Join-Path $installDir 'simulator.html')
    if ($expected.Hash -ne $installed.Hash) { throw 'Installed simulator HTML differs from source.' }
    # COM can cache the library after FinalReleaseComObject. The child must exit
    # before the uninstall test attempts to remove the in-process COM DLL.
    & (Join-Path $PSHOME 'pwsh.exe') -NoProfile -NonInteractive -Command {
        $ErrorActionPreference = 'Stop'
        $classId = [Guid] 'd74256dc-ee60-4e76-84dc-1b39c5563b62'
        $type = [Type]::GetTypeFromCLSID($classId, $true)
        $service = [Activator]::CreateInstance($type)
        if ($null -eq $service) {
            throw 'RasmKey COM activation returned no text service.'
        }
        [Runtime.InteropServices.Marshal]::FinalReleaseComObject($service) | Out-Null
    }
    if ($LASTEXITCODE -ne 0) {
        throw "RasmKey COM activation failed with exit code $LASTEXITCODE."
    }
    Write-Host 'RasmKey TSF registration and COM activation passed.'
} finally {
    & $installer -Uninstall
}
$dll = Join-Path $env:ProgramFiles 'RasmKey/RasmKey.dll'
if (Test-Path -LiteralPath $dll) {
    throw 'RasmKey uninstall did not remove the installed DLL.'
}
