# SPDX-License-Identifier: GPL-2.0-only
<#
.SYNOPSIS
    Builds the signed CPU Lab installer (MSIX) and a folder ready to copy to lab PCs (Q8).

.DESCRIPTION
    One command for the whole Windows build:
      1. Checks that Visual Studio, CMake and vcpkg are installed.
      2. Builds the CPU Lab libraries and engines (scripts\build-app-deps.ps1) if needed.
      3. Makes a classroom signing certificate the first time (CN=CPU Lab Classroom), kept in
         your Windows certificate store, and exports its public part (.cer).
      4. Builds the app as an MSIX package and signs it.
      5. Checks the package: CpuLab.exe, the three engines, LICENSE and THIRD-PARTY-NOTICES.md
         are inside; the Windows App SDK runtime is NOT inside (Windows installs it separately).
      6. Puts the .msix, the .cer, Install-CpuLab.ps1 and a .zip of CPU Lab's source code (so
         the GPL source goes with every copy) in out\release\CpuLab-<version>-x64, plus a .zip
         of that folder.

    Run it in PowerShell from the repository folder. The first run takes a while, because
    vcpkg builds the engines.

.PARAMETER CertificateThumbprint
    Sign with a certificate you already have (in Cert:\CurrentUser\My) instead of the classroom
    certificate. Its subject must match Publisher in app\CpuLab\Package.appxmanifest.

.PARAMETER Unsigned
    Build the package without signing it (only to check that it builds).

.EXAMPLE
    .\scripts\package-msix.ps1
#>
[CmdletBinding()]
param(
    [string] $CertificateThumbprint = '',
    [switch] $Unsigned
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$repo = Split-Path -Parent $PSScriptRoot
$publisher = 'CN=CPU Lab Classroom'
$runtimeName = 'Microsoft.WindowsAppRuntime.2'

function Step([string] $text) { Write-Host "==> $text" -ForegroundColor Cyan }
function Fail([string] $text) { Write-Host $text -ForegroundColor Red; exit 1 }
function Run([string] $what, [scriptblock] $command) {
    & $command
    if ($LASTEXITCODE -ne 0) { Fail "$what failed (exit code $LASTEXITCODE). Send the error text above to get help." }
}

# --- 1. Tools -----------------------------------------------------------------------------------
Step 'Checking the tools'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { Fail 'Visual Studio 2022 is not installed. See docs\08-release.md, part 1.' }
$msbuild = & $vswhere -latest -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { Fail 'MSBuild was not found. Install Visual Studio 2022 with "Desktop development with C++".' }
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { Fail 'CMake was not found. Install CMake 3.25 or newer and tick "Add CMake to the PATH".' }
if (-not $env:VCPKG_ROOT -or -not (Test-Path (Join-Path $env:VCPKG_ROOT 'vcpkg.exe'))) {
    Fail 'vcpkg was not found. Install it and set VCPKG_ROOT (docs\08-release.md, part 1).'
}
Write-Host "    MSBuild: $msbuild"

# --- 2. Libraries and engines -------------------------------------------------------------------
$deps = Join-Path $repo 'out\deps\x64\Release'
if (-not (Test-Path (Join-Path $deps 'lib\engines\unicorn.lib'))) {
    Step 'Building the CPU Lab libraries and engines (first time only, this takes a while)'
    & (Join-Path $PSScriptRoot 'build-app-deps.ps1') -Configurations Release
} else {
    Step 'Libraries and engines already built (delete out\deps to build them again)'
}

# --- 3. Signing certificate ---------------------------------------------------------------------
$thumb = ''
$cerOut = $null
if (-not $Unsigned) {
    if ($CertificateThumbprint) {
        $cert = Get-Item "Cert:\CurrentUser\My\$CertificateThumbprint" -ErrorAction SilentlyContinue
        if (-not $cert) { Fail "No certificate with thumbprint $CertificateThumbprint in Cert:\CurrentUser\My." }
    } else {
        $cert = Get-ChildItem Cert:\CurrentUser\My |
            Where-Object { $_.Subject -eq $publisher -and $_.HasPrivateKey -and $_.NotAfter -gt (Get-Date).AddDays(30) } |
            Sort-Object NotAfter -Descending | Select-Object -First 1
        if (-not $cert) {
            Step "Making the classroom signing certificate ($publisher, valid 3 years)"
            # Code signing (1.3.6.1.5.5.7.3.3), not a certificate authority: Microsoft's recipe
            # for signing an MSIX package yourself.
            $cert = New-SelfSignedCertificate -Type Custom -Subject $publisher `
                -KeyUsage DigitalSignature -FriendlyName 'CPU Lab classroom signing' `
                -CertStoreLocation 'Cert:\CurrentUser\My' -NotAfter (Get-Date).AddYears(3) `
                -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3', '2.5.29.19={text}')
        } else {
            Step "Using the classroom certificate made earlier (valid until $($cert.NotAfter.ToString('yyyy-MM-dd')))"
        }
    }
    if ($cert.Subject -ne $publisher) {
        Write-Host "    Certificate subject '$($cert.Subject)' differs from '$publisher'." -ForegroundColor Yellow
        Write-Host '    Change Publisher in app\CpuLab\Package.appxmanifest to the certificate subject.' -ForegroundColor Yellow
    }
    $thumb = $cert.Thumbprint
}

# --- 4. Build the package -----------------------------------------------------------------------
$version = ([xml](Get-Content (Join-Path $repo 'app\CpuLab\Package.appxmanifest'))).Package.Identity.Version
$short = ($version -split '\.')[0..2] -join '.'
$msixDir = Join-Path $repo 'out\msix'
if (Test-Path $msixDir) { Remove-Item -Recurse -Force $msixDir }

Step 'Restoring the Windows App SDK packages'
$sln = Join-Path $repo 'app\CpuLab.sln'
Run 'Restore' { & $msbuild $sln -t:Restore -p:RestorePackagesConfig=true -v:minimal }

Step "Building and packaging CPU Lab $short"
# AppxPackageDir is passed here as well as in CpuLab.vcxproj, because the Windows App SDK's own
# build files reset it to the output folder; a command-line value always wins.
$props = @('-p:Configuration=Release', '-p:Platform=x64', '-p:CpuLabPackage=true',
    "-p:AppxPackageDir=$msixDir/")  # "/" not "\": a "\" before a closing quote breaks paths with spaces
if ($thumb) { $props += "-p:PackageCertificateThumbprint=$thumb" }
Run 'Build' { & $msbuild $sln -t:Rebuild -m -v:minimal @props }

$msix = Get-ChildItem $msixDir -Recurse -Filter '*.msix' |
    Where-Object { $_.Name -like 'CpuLab_*' } | Select-Object -First 1
if (-not $msix) { Fail "The build finished but no CpuLab .msix was found in $msixDir." }

# --- 5. Check what is inside ---------------------------------------------------------------------
Step "Checking $($msix.Name)"
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::OpenRead($msix.FullName)
try {
    $names = $zip.Entries | ForEach-Object { [Uri]::UnescapeDataString($_.FullName) }
    $manifestEntry = $zip.Entries | Where-Object { $_.FullName -eq 'AppxManifest.xml' }
    $reader = New-Object System.IO.StreamReader($manifestEntry.Open())
    $manifestText = $reader.ReadToEnd()
    $reader.Close()
} finally {
    $zip.Dispose()
}
$problems = @()
foreach ($need in @('CpuLab.exe', 'capstone.dll', 'keystone.dll', 'unicorn.dll', 'LICENSE', 'THIRD-PARTY-NOTICES.md', 'resources.pri')) {
    if ($names -notcontains $need) { $problems += "missing: $need" }
}
foreach ($mustNot in @('Microsoft.UI.Xaml.dll', 'Microsoft.WindowsAppRuntime.dll')) {
    if ($names -contains $mustNot) { $problems += "should not be inside (it belongs to Microsoft's runtime): $mustNot" }
}
if ($manifestText -notmatch "PackageDependency[^>]*Name=`"$([regex]::Escape($runtimeName))`"") {
    $problems += "the package does not declare that it needs $runtimeName"
}
if ($problems) {
    $problems | ForEach-Object { Write-Host "    $_" -ForegroundColor Red }
    Fail 'The package is not right. Send the lines above to get help.'
}
$minRuntime = if ($manifestText -match "PackageDependency[^>]*Name=`"$([regex]::Escape($runtimeName))`"[^>]*MinVersion=`"([0-9.]+)`"") { $Matches[1] } else { '?' }
Write-Host "    OK: $($names.Count) files; needs $runtimeName $minRuntime or newer"

# --- 6. Release folder ---------------------------------------------------------------------------
$name = "CpuLab-$short-x64"
$release = Join-Path $repo "out\release\$name"
if (Test-Path $release) { Remove-Item -Recurse -Force $release }
New-Item -ItemType Directory -Force $release | Out-Null
Copy-Item $msix.FullName (Join-Path $release "CpuLab-$short-x64.msix")

# Microsoft's packages that CPU Lab's package needs (the C++ runtime "VCLibs" and the Windows App
# SDK runtime), so a lab PC needs no downloads. They go beside CPU Lab's package, not inside it,
# and Install-CpuLab.ps1 installs them as Windows' own shared packages.
function Get-PackageIdentity([string] $path) {
    $zip = [System.IO.Compression.ZipFile]::OpenRead($path)
    try {
        $entry = $zip.Entries | Where-Object { $_.FullName -eq 'AppxManifest.xml' }
        if (-not $entry) { return $null }
        $reader = New-Object System.IO.StreamReader($entry.Open())
        $xml = [xml]$reader.ReadToEnd()
        $reader.Close()
        return $xml.Package.Identity
    } finally {
        $zip.Dispose()
    }
}
$needed = @(([xml]$manifestText).Package.Dependencies.PackageDependency)
$kits = Join-Path ${env:ProgramFiles(x86)} 'Microsoft SDKs\Windows Kits\10\ExtensionSDKs'
$candidates = @()
$candidates += Get-ChildItem $msix.DirectoryName -Recurse -Include *.appx, *.msix -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -ne $msix.FullName -and $_.FullName -match '\\x64\\' }
$candidates += Get-ChildItem $kits -Recurse -Include 'Microsoft.VCLibs.x64.14.00*.appx' -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match '\\Retail\\x64\\' }
$candidates += Get-ChildItem (Join-Path $repo 'app\packages') -Recurse -Include "$runtimeName.msix" -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match 'win10-x64' }
$depDir = Join-Path $release 'Dependencies'
New-Item -ItemType Directory -Force $depDir | Out-Null
$missing = @()
foreach ($dep in $needed) {
    $match = $candidates | ForEach-Object {
        $id = Get-PackageIdentity $_.FullName
        if ($id -and $id.Name -eq $dep.Name -and [version]$id.Version -ge [version]$dep.MinVersion) {
            [pscustomobject]@{ File = $_; Version = [version]$id.Version }
        }
    } | Sort-Object Version -Descending | Select-Object -First 1
    if ($match) {
        Copy-Item $match.File.FullName $depDir
        Write-Host "    Needs $($dep.Name) $($dep.MinVersion): added $($match.File.Name) ($($match.Version))"
    } else {
        $missing += "$($dep.Name) $($dep.MinVersion)"
    }
}
if ($missing) { Fail "No package found for: $($missing -join ', '). Is Visual Studio's C++ WinUI workload installed?" }
Copy-Item (Join-Path $PSScriptRoot 'Install-CpuLab.ps1') $release
Copy-Item (Join-Path $repo 'LICENSE') $release
Copy-Item (Join-Path $repo 'THIRD-PARTY-NOTICES.md') $release
# The GPL asks that the source goes with every copy, so put CPU Lab's own source beside it. The
# engines' sources are named, with their versions and patches, in THIRD-PARTY-NOTICES.md and
# vcpkg-overlay (which is inside this zip).
$git = Get-Command git -ErrorAction SilentlyContinue
if ($git -and (Test-Path (Join-Path $repo '.git'))) {
    & git -C $repo archive --format=zip --prefix="cpu-lab-$short/" -o (Join-Path $release "CpuLab-$short-source.zip") HEAD
    if ($LASTEXITCODE -ne 0) { Fail 'Could not make the source zip with git archive.' }
    $dirty = & git -C $repo status --porcelain --untracked-files=no
    if ($dirty) { Write-Host '    Note: you have changes that are not committed; the source zip has the last commit only.' -ForegroundColor Yellow }
} else {
    Write-Host '    Note: git was not found, so no source zip was made. Add the source before you share this.' -ForegroundColor Yellow
}
if ($thumb) {
    Export-Certificate -Cert "Cert:\CurrentUser\My\$thumb" -FilePath (Join-Path $release 'CpuLab-classroom.cer') | Out-Null
}
@"
CPU Lab $short for 64-bit Windows 10 (1809 or newer) and Windows 11

Install on each lab PC (you need administrator rights once; students do not):
  1. Copy this whole folder to the PC.
  2. Open the Start menu, type PowerShell, right-click "Windows PowerShell" and choose
     "Run as administrator".
  3. Go to this folder, for example:  cd C:\Users\Public\Downloads\$name
  4. Type:  powershell -ExecutionPolicy Bypass -File .\Install-CpuLab.ps1

The Dependencies folder holds Microsoft's own packages that CPU Lab needs (the Visual C++
runtime and the Windows App SDK runtime). The script installs them too, so the PC needs no
internet connection.

To remove CPU Lab from the PC, run step 4 with -Uninstall at the end.

CPU Lab is free software under the GNU GPL, version 2 (see LICENSE). Its source code is in
CpuLab-$short-source.zip in this folder.
"@ | Set-Content -Encoding UTF8 (Join-Path $release 'README.txt')
$zipPath = Join-Path $repo "out\release\$name.zip"
if (Test-Path $zipPath) { Remove-Item -Force $zipPath }
Compress-Archive -Path "$release\*" -DestinationPath $zipPath

Write-Host ''
Write-Host "Done. Copy this folder to the lab PCs: $release" -ForegroundColor Green
Write-Host "Or share the zip: $zipPath" -ForegroundColor Green
if (-not $thumb) { Write-Host 'The package is NOT signed, so Windows will not install it.' -ForegroundColor Yellow }
