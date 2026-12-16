# SPDX-License-Identifier: GPL-2.0-only
# Starts CpuLab.exe, waits, and fails if the app closed by itself or never showed its window.
# CI runs it on every build, so a crash at startup can't reach a release again.
#
#   powershell -ExecutionPolicy Bypass -File .\scripts\smoke-test-app.ps1 -Exe .\dist\CpuLab.exe
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [int]$Seconds = 20
)
$ErrorActionPreference = 'Stop'

$path = (Resolve-Path $Exe).Path
Write-Host "==> Starting $path"
$process = Start-Process -FilePath $path -WorkingDirectory (Split-Path $path) -PassThru

$deadline = (Get-Date).AddSeconds($Seconds)
$window = $false
while ((Get-Date) -lt $deadline) {
    Start-Sleep -Seconds 1
    if ($process.HasExited) { break }
    $process.Refresh()
    if ($process.MainWindowHandle -ne [IntPtr]::Zero) { $window = $true }
}

if ($process.HasExited) {
    $code = '0x{0:X8}' -f $process.ExitCode
    throw "CpuLab.exe closed by itself after starting (exit code $code). It crashed at startup."
}
Stop-Process -Id $process.Id -Force
if (-not $window) {
    throw "CpuLab.exe kept running but never showed its main window within $Seconds seconds."
}
Write-Host "    OK: CpuLab.exe opened its window and stayed open for $Seconds seconds."
