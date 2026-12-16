# SPDX-License-Identifier: GPL-2.0-only
<#
.SYNOPSIS
  Makes a draft GitHub release for a version tag, with the installer and the source attached.

.DESCRIPTION
  GitHub runs this after package-msix.ps1 and test-install.ps1 have passed for a tag such as
  v1.0.0. It checks that the tag matches the app's version, takes the text from
  docs/release-notes-<major>.<minor>.md, and makes a draft release with:
    - CpuLab-<version>-x64.zip     the whole installer folder
    - CpuLab-<version>-source.zip  CPU Lab's source code (GPL)
  The release stays a draft until a person checks it and presses Publish on GitHub.

  If the release already exists, because someone made it (and with it the tag) on GitHub's
  website, it adds the two files to that release and leaves its text as it is.
#>
param([Parameter(Mandatory)][string]$Tag)

$ErrorActionPreference = 'Stop'
function Fail([string]$message) { Write-Host "Error: $message" -ForegroundColor Red; exit 1 }

$repo = Split-Path -Parent $PSScriptRoot
if ($Tag -notmatch '^v(\d+)\.(\d+)\.(\d+)$') { Fail "The tag '$Tag' is not like v1.0.0." }
$version = $Tag.Substring(1)
$notes = Join-Path $repo "docs\release-notes-$($Matches[1]).$($Matches[2]).md"

$zip = Join-Path $repo "out\release\CpuLab-$version-x64.zip"
$source = Join-Path $repo "out\release\CpuLab-$version-x64\CpuLab-$version-source.zip"
if (-not (Test-Path $zip)) { Fail "No $zip. Does the version in Package.appxmanifest match the tag $Tag?" }
if (-not (Test-Path $source)) { Fail "No $source." }
if (-not (Test-Path $notes)) { Fail "No release notes at $notes." }

# GitHub shows the release title itself, so leave out the notes' own top heading.
$body = Join-Path $env:RUNNER_TEMP 'release-body.md'
Get-Content $notes | Where-Object { $_ -notmatch '^# ' } | Set-Content -Encoding utf8 $body

& gh release view $Tag *> $null
if ($LASTEXITCODE -eq 0) {
    & gh release upload $Tag $zip $source --clobber
    if ($LASTEXITCODE -ne 0) { Fail "gh could not add the files to the release $Tag." }
    Write-Host "Done: added $(Split-Path -Leaf $zip) and $(Split-Path -Leaf $source) to the release $Tag." -ForegroundColor Green
    exit 0
}

& gh release create $Tag --draft --verify-tag --title "CPU Lab $version" --notes-file $body $zip $source
if ($LASTEXITCODE -ne 0) { Fail 'gh could not make the draft release.' }
Write-Host "Done: draft release CPU Lab $version with $(Split-Path -Leaf $zip) and $(Split-Path -Leaf $source)." -ForegroundColor Green
