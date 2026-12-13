# SPDX-License-Identifier: GPL-2.0-only
<#
.SYNOPSIS
    Installs CPU Lab on a lab PC for every student who signs in to it.

.DESCRIPTION
    Run once on each PC, as an administrator, from the folder that holds this script and the
    CPU Lab .msix (and CpuLab-classroom.cer when the package is signed with the classroom
    certificate). It:
      1. Trusts the classroom certificate (Local Computer > Trusted People), so Windows accepts
         the package. Only this certificate's packages are trusted, nothing else.
      2. Checks that Microsoft's Windows App SDK runtime (2.x) is installed. If it is not, it runs
         Microsoft's runtime installer when one is in this folder, or says where to get it.
      3. Installs CPU Lab for all users of the PC (and for you straight away).

    To remove CPU Lab later, add -Uninstall.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\Install-CpuLab.ps1

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\Install-CpuLab.ps1 -Uninstall
#>
[CmdletBinding()]
param([switch] $Uninstall)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$here = $PSScriptRoot
$runtimeName = 'Microsoft.WindowsAppRuntime.2'
$minRuntime = [version]'2.7.2.0' # replaced below by what the .msix itself asks for

function Say([string] $text) { Write-Host "==> $text" -ForegroundColor Cyan }
function Stop-With([string] $text) {
    Write-Host $text -ForegroundColor Red
    Read-Host 'Press Enter to close'
    exit 1
}

$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $admin) {
    Stop-With 'Please run this as an administrator: open PowerShell with "Run as administrator", go to this folder and type: powershell -ExecutionPolicy Bypass -File .\Install-CpuLab.ps1'
}

if ($Uninstall) {
    Say 'Removing CPU Lab'
    Get-AppxProvisionedPackage -Online | Where-Object DisplayName -eq 'CpuLab' |
        ForEach-Object { Remove-AppxProvisionedPackage -Online -PackageName $_.PackageName | Out-Null }
    Get-AppxPackage -AllUsers -Name 'CpuLab' | ForEach-Object { Remove-AppxPackage -AllUsers -Package $_.PackageFullName }
    Write-Host 'CPU Lab is removed. The classroom certificate and Microsoft runtime stay; they are harmless.' -ForegroundColor Green
    exit 0
}

$msix = Get-ChildItem $here -Filter 'CpuLab*.msix' | Sort-Object LastWriteTime -Descending | Select-Object -First 1
if (-not $msix) { Stop-With "No CPU Lab .msix file in $here." }

# The runtime version the package needs, as written in its own manifest.
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::OpenRead($msix.FullName)
try {
    $entry = $zip.Entries | Where-Object { $_.FullName -eq 'AppxManifest.xml' }
    $reader = New-Object System.IO.StreamReader($entry.Open())
    $manifest = [xml]$reader.ReadToEnd()
    $reader.Close()
} finally {
    $zip.Dispose()
}
$dep = $manifest.Package.Dependencies.PackageDependency | Where-Object { $_.Name -eq $runtimeName } | Select-Object -First 1
if ($dep) { $minRuntime = [version]$dep.MinVersion }

# 1. Certificate
$cer = Join-Path $here 'CpuLab-classroom.cer'
if (Test-Path $cer) {
    Say 'Trusting the CPU Lab classroom certificate'
    Import-Certificate -FilePath $cer -CertStoreLocation 'Cert:\LocalMachine\TrustedPeople' | Out-Null
}

# 2. Microsoft's Windows App SDK runtime
Say "Checking Microsoft's Windows App SDK runtime ($minRuntime or newer)"
function Test-Runtime {
    $found = Get-AppxPackage -AllUsers -Name $runtimeName |
        Where-Object { $_.Architecture -eq 'X64' -and [version]$_.Version -ge $minRuntime }
    return [bool]$found
}
if (-not (Test-Runtime)) {
    $installer = Get-ChildItem $here -Filter 'windowsappruntimeinstall-x64*.exe' | Select-Object -First 1
    if (-not $installer) {
        Stop-With @"
Microsoft's Windows App SDK runtime is not installed on this PC.
  1. On Microsoft's "Latest Windows App SDK downloads" page, find version $($minRuntime.ToString(3)) or newer (2.x)
     and download "Installer (x64)" (windowsappruntimeinstall-x64.exe).
  2. Put that file in this folder: $here
  3. Run this script again.
"@
    }
    Say "Installing Microsoft's runtime with $($installer.Name)"
    $p = Start-Process -FilePath $installer.FullName -ArgumentList '--quiet' -Wait -PassThru
    if ($p.ExitCode -ne 0 -or -not (Test-Runtime)) {
        Stop-With "Microsoft's runtime installer did not finish (exit code $($p.ExitCode)). Is it version $($minRuntime.ToString(3)) or newer?"
    }
}

# 3. CPU Lab for every user, and for this user now
Say "Installing $($msix.Name) for all users"
Add-AppxProvisionedPackage -Online -PackagePath $msix.FullName -SkipLicense | Out-Null
Add-AppxPackage -Path $msix.FullName -ForceUpdateFromAnyVersion
Write-Host 'CPU Lab is installed. Students find it in the Start menu.' -ForegroundColor Green
