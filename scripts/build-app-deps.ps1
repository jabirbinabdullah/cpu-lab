# SPDX-License-Identifier: GPL-2.0-only
<#
.SYNOPSIS
    Builds the CPU Lab libraries and engines that the Windows app (app\CpuLab) links against.

.DESCRIPTION
    Run this once before opening app\CpuLab.sln in Visual Studio, and again after changing anything
    outside the app folder. It uses vcpkg to build Capstone, Keystone and Unicorn, builds the CPU Lab
    libraries with CMake, and installs everything into out\deps\x64\<Configuration>, which is where
    CpuLab.vcxproj looks.

    Needs: Visual Studio 2022 with the "Desktop development with C++" workload, CMake 3.25 or
    newer, and vcpkg with the VCPKG_ROOT environment variable set.

.EXAMPLE
    .\scripts\build-app-deps.ps1
    .\scripts\build-app-deps.ps1 -Configurations Release
#>
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string[]] $Configurations = @('Debug', 'Release')
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$repo = Split-Path -Parent $PSScriptRoot
if (-not $env:VCPKG_ROOT -or -not (Test-Path (Join-Path $env:VCPKG_ROOT 'scripts\buildsystems\vcpkg.cmake'))) {
    throw 'Set VCPKG_ROOT to the folder where vcpkg is installed (see README.md, "Build the Windows app").'
}

$build = Join-Path $repo 'out\build-app-deps-x64'
$toolchain = Join-Path $env:VCPKG_ROOT 'scripts\buildsystems\vcpkg.cmake'

function Invoke-Step([string] $what, [scriptblock] $command) {
    Write-Host "==> $what" -ForegroundColor Cyan
    & $command
    if ($LASTEXITCODE -ne 0) { throw "$what failed (exit code $LASTEXITCODE)." }
}

Invoke-Step 'Configure (vcpkg builds the engines the first time; this can take a while)' {
    cmake -S $repo -B $build -G 'Visual Studio 17 2022' -A x64 `
        "-DCMAKE_TOOLCHAIN_FILE=$toolchain" `
        -DVCPKG_TARGET_TRIPLET=x64-windows `
        "-DVCPKG_INSTALLED_DIR=$(Join-Path $repo 'out\vcpkg_installed')" `
        -DCPULAB_BUILD_TESTS=OFF
}

foreach ($config in $Configurations) {
    $prefix = Join-Path $repo "out\deps\x64\$config"
    Invoke-Step "Build $config" { cmake --build $build --config $config --parallel }
    Invoke-Step "Install $config into $prefix" { cmake --install $build --config $config --prefix $prefix }
}

Write-Host 'Done. Open app\CpuLab.sln in Visual Studio and build the x64 configuration.' -ForegroundColor Green
