# SPDX-License-Identifier: GPL-2.0-only
<#
.SYNOPSIS
    Installs the CPU Lab installer folder the way a lab PC would, starts the installed app,
    then removes it again. CI runs it on every build, so a broken installer can't reach a release.

.DESCRIPTION
    Needs administrator rights (GitHub's Windows PCs have them). Steps:
      1. Finds the installer folder made by scripts\package-msix.ps1 (out\release\CpuLab-*-x64).
      2. If Microsoft's Windows App SDK runtime is missing, installs it from the Windows App SDK
         NuGet package that the build restored (a lab PC gets it from Microsoft's own installer).
      3. Runs Install-CpuLab.ps1 from the installer folder, exactly as a teacher would.
      4. Starts CPU Lab from its Start menu entry and checks that it opens its window and stays open.
      5. Runs Install-CpuLab.ps1 -Uninstall and checks that CPU Lab is gone.

    powershell -ExecutionPolicy Bypass -File .\scripts\test-install.ps1
#>
param(
    [string] $Release = '',
    [int] $Seconds = 20
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$runtimeName = 'Microsoft.WindowsAppRuntime.2'

function Step([string] $text) { Write-Host "==> $text" -ForegroundColor Cyan }

# 1. The installer folder
if (-not $Release) {
    $folder = Get-ChildItem (Join-Path $repo 'out\release') -Directory -Filter 'CpuLab-*-x64' |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $folder) { throw 'No installer folder in out\release. Run scripts\package-msix.ps1 first.' }
    $Release = $folder.FullName
}
Step "Installer folder: $Release"
Get-ChildItem $Release | ForEach-Object { Write-Host "    $($_.Name)" }
if (-not (Test-Path (Join-Path $Release 'CpuLab-classroom.cer'))) {
    throw 'The installer folder has no CpuLab-classroom.cer, so the package is not signed.'
}

# 2. Microsoft's runtime
if (-not (Get-AppxPackage -AllUsers -Name $runtimeName | Where-Object { $_.Architecture -eq 'X64' })) {
    Step "Installing $runtimeName from the restored NuGet package"
    $found = Get-ChildItem (Join-Path $repo 'app\packages') -Recurse -Filter '*.msix' -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match 'x64' }
    $found | ForEach-Object { Write-Host "    found: $($_.FullName.Substring($repo.Length + 1))" }
    $framework = $found | Where-Object { $_.Name -like "$runtimeName*.msix" -or $_.Name -like 'Microsoft.WindowsAppRuntime.*.msix' } |
        Where-Object { $_.Name -notmatch 'DDLM|Main|Singleton' } | Select-Object -First 1
    if (-not $framework) { throw "No $runtimeName framework .msix found in app\packages (list above)." }
    Add-AppxPackage -Path $framework.FullName
}
Get-AppxPackage -AllUsers -Name $runtimeName | ForEach-Object { Write-Host "    runtime: $($_.Name) $($_.Version) $($_.Architecture)" }

# 3. Install, as a teacher would
Step 'Running Install-CpuLab.ps1'
& powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File (Join-Path $Release 'Install-CpuLab.ps1')
if ($LASTEXITCODE -ne 0) { throw "Install-CpuLab.ps1 failed (exit code $LASTEXITCODE)." }
$package = Get-AppxPackage | Where-Object { $_.Name -like '*CpuLab*' } | Select-Object -First 1
if (-not $package) { throw 'Install-CpuLab.ps1 finished, but CPU Lab is not installed.' }
Write-Host "    installed: $($package.PackageFullName)"
if (-not (Get-AppxProvisionedPackage -Online | Where-Object { $_.DisplayName -eq $package.Name })) {
    throw 'CPU Lab is installed for this user but not for all users (not provisioned).'
}

# 4. Start the installed app
Step 'Starting the installed CPU Lab'
Get-Process CpuLab -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Process explorer.exe "shell:AppsFolder\$($package.PackageFamilyName)!App"
$deadline = (Get-Date).AddSeconds($Seconds)
$process = $null
$window = $false
while ((Get-Date) -lt $deadline) {
    Start-Sleep -Seconds 1
    $process = Get-Process CpuLab -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($process -and $process.MainWindowHandle -ne [IntPtr]::Zero) { $window = $true }
}
if (-not $process) { throw "The installed CPU Lab did not start, or closed within $Seconds seconds." }
if (-not $window) { throw "The installed CPU Lab kept running but never showed its window within $Seconds seconds." }
Write-Host "    OK: $($process.Path) opened its window and stayed open for $Seconds seconds."
Stop-Process -Id $process.Id -Force
Start-Sleep -Seconds 2

# 5. Remove it again
Step 'Running Install-CpuLab.ps1 -Uninstall'
& powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File (Join-Path $Release 'Install-CpuLab.ps1') -Uninstall
if ($LASTEXITCODE -ne 0) { throw "Install-CpuLab.ps1 -Uninstall failed (exit code $LASTEXITCODE)." }
if (Get-AppxPackage | Where-Object { $_.Name -like '*CpuLab*' }) { throw 'CPU Lab is still installed after -Uninstall.' }
Write-Host '    OK: the installer folder installs, starts and removes CPU Lab.' -ForegroundColor Green
