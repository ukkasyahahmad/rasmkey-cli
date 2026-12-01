#Requires -RunAsAdministrator
param([switch]$Uninstall)

$ErrorActionPreference = 'Stop'
if ([System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture -ne 'X64' -or
    -not [Environment]::Is64BitProcess) {
    throw 'This RasmKey package requires x64 Windows and an x64 PowerShell session.'
}

$directory = Join-Path $env:ProgramFiles 'RasmKey'
$dll = Join-Path $directory 'RasmKey.dll'
$regsvr = Join-Path $env:SystemRoot 'System32/regsvr32.exe'

function Invoke-Registration([bool]$Remove) {
    $flags = if ($Remove) { '/s /u' } else { '/s' }
    $process = Start-Process -FilePath $regsvr -ArgumentList "$flags `"$dll`"" -Wait -PassThru
    if ($process.ExitCode -ne 0) {
        throw "RasmKey registration returned exit code $($process.ExitCode)."
    }
}

# Give the simulator its own PATH entry so uninstall can remove it independently.
$bin = Join-Path $directory 'bin'
function Update-SimulatorPath([bool]$Remove) {
    $registry = [Microsoft.Win32.Registry]::LocalMachine.OpenSubKey(
        'SYSTEM\CurrentControlSet\Control\Session Manager\Environment', $true)
    try {
        $path = $registry.GetValue('Path', '', 'DoNotExpandEnvironmentNames')
        $entries = $path -split ';'
        if ($Remove) {
            if ($entries -notcontains $bin) { return }
            $newPath = ($entries -ne $bin) -join ';'
        } else {
            if ($entries -contains $bin) { return }
            $newPath = $path.TrimEnd(';') + ';' + $bin
        }
        $registry.SetValue('Path', $newPath, $registry.GetValueKind('Path'))
    } finally {
        $registry.Dispose()
    }
    if (-not ('RasmKey.EnvironmentChange' -as [type])) {
        Add-Type -Namespace RasmKey -Name EnvironmentChange -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("user32.dll", CharSet=System.Runtime.InteropServices.CharSet.Unicode)]
public static extern System.IntPtr SendMessageTimeout(System.IntPtr hwnd, uint message,
    System.IntPtr wparam, string lparam, uint flags, uint timeout, out System.IntPtr result);
'@
    }
    $result = [IntPtr]::Zero
    [void][RasmKey.EnvironmentChange]::SendMessageTimeout(
        [IntPtr]0xffff, 0x1a, [IntPtr]::Zero, 'Environment', 2, 1000, [ref]$result)
}

if ($Uninstall) {
    if (Test-Path -LiteralPath $dll) {
        Invoke-Registration $true
        try {
            Remove-Item -LiteralPath $dll
        } catch [System.IO.IOException], [System.UnauthorizedAccessException] {
            Write-Warning 'RasmKey is unregistered. Close applications using it, then rerun uninstall to remove the DLL.'
            return
        }
    }
    Update-SimulatorPath $true
    foreach ($file in @((Join-Path $bin 'rasmkeysim.cmd'), (Join-Path $directory 'simulator.html'))) {
        if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
    }
    Write-Host 'RasmKey has been unregistered.'
} else {
    New-Item -ItemType Directory -Force $directory | Out-Null
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'RasmKey.dll') -Destination $dll
    New-Item -ItemType Directory -Force $bin | Out-Null
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'simulator.html') -Destination $directory
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'rasmkeysim.cmd') -Destination $bin
    Invoke-Registration $false
    Update-SimulatorPath $false
    Write-Host 'RasmKey is registered. Select it from the input menu or add it under Arabic (Saudi Arabia).'
}
