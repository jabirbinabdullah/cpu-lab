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
      2. Installs Microsoft's packages that CPU Lab needs (the Visual C++ runtime and the Windows
         App SDK runtime) from the Dependencies folder, unless the PC already has them.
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
function Get-Manifest([string] $path) {
    $zip = [System.IO.Compression.ZipFile]::OpenRead($path)
    try {
        $entry = $zip.Entries | Where-Object { $_.FullName -eq 'AppxManifest.xml' }
        $reader = New-Object System.IO.StreamReader($entry.Open())
        $xml = [xml]$reader.ReadToEnd()
        $reader.Close()
        return $xml
    } finally {
        $zip.Dispose()
    }
}
$manifest = Get-Manifest $msix.FullName
$dep = $manifest.Package.Dependencies.PackageDependency | Where-Object { $_.Name -eq $runtimeName } | Select-Object -First 1
if ($dep) { $minRuntime = [version]$dep.MinVersion }

# 1. Certificate
$cer = Join-Path $here 'CpuLab-classroom.cer'
if (Test-Path $cer) {
    Say 'Trusting the CPU Lab classroom certificate'
    Import-Certificate -FilePath $cer -CertStoreLocation 'Cert:\LocalMachine\TrustedPeople' | Out-Null
}

# 2. Microsoft's packages that CPU Lab needs. Windows installs each only if the PC does not
#    already have it (or a newer one).
$deps = @(Get-ChildItem (Join-Path $here 'Dependencies') -Recurse -Include *.appx, *.msix -ErrorAction SilentlyContinue |
    ForEach-Object { $_.FullName })
function Test-Runtime {
    $found = Get-AppxPackage -AllUsers -Name $runtimeName |
        Where-Object { $_.Architecture -eq 'X64' -and [version]$_.Version -ge $minRuntime }
    return [bool]$found
}
$hasRuntimeFile = [bool]($deps | Where-Object { (Split-Path $_ -Leaf) -like "$runtimeName*" })
if (-not (Test-Runtime) -and -not $hasRuntimeFile) {
    Stop-With @"
Microsoft's Windows App SDK runtime ($($minRuntime.ToString(3)) or newer) is not installed on this PC,
and the Dependencies folder that comes with CPU Lab is missing. Copy the whole CPU Lab folder
again, including Dependencies, and run this script again.
"@
}
if ($deps) {
    Say "Microsoft's packages that CPU Lab needs: $(($deps | ForEach-Object { Split-Path $_ -Leaf }) -join ', ')"
}

# 3. CPU Lab for every user, and for this user now
Say "Installing $($msix.Name) for all users"
if ($deps) {
    Add-AppxProvisionedPackage -Online -PackagePath $msix.FullName -DependencyPackagePath $deps -SkipLicense | Out-Null
} else {
    Add-AppxProvisionedPackage -Online -PackagePath $msix.FullName -SkipLicense | Out-Null
}

# Windows may have registered it for this account already. If not, pass only the Microsoft packages
# this account lacks: passing one that a running program is using fails with 0x80073D02.
$app = $manifest.Package.Identity
$registered = Get-AppxPackage -Name $app.Name | Where-Object { [version]$_.Version -eq [version]$app.Version }
if (-not $registered) {
    $missing = @($deps | Where-Object {
        $id = (Get-Manifest $_).Package.Identity
        -not (Get-AppxPackage -Name $id.Name | Where-Object {
            $_.Architecture -eq $id.ProcessorArchitecture -and [version]$_.Version -ge [version]$id.Version })
    })
    if ($missing) {
        Add-AppxPackage -Path $msix.FullName -DependencyPath $missing -ForceUpdateFromAnyVersion
    } else {
        Add-AppxPackage -Path $msix.FullName -ForceUpdateFromAnyVersion
    }
}
if (-not (Test-Runtime)) { Stop-With "CPU Lab was installed, but Microsoft's Windows App SDK runtime $($minRuntime.ToString(3)) is still missing." }
Write-Host 'CPU Lab is installed. Students find it in the Start menu.' -ForegroundColor Green
