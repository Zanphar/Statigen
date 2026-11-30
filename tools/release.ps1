# Cuts a release in one step, mirroring release.sh for cmd users.
#
#   release.bat 1.1.0      an explicit version
#   release.bat patch      patch, minor or major, from the current version
#   release.bat --dry-run patch  show the planned bump; edit nothing
#
# The version of record is kVersion in src/common.hpp; this script keeps
# CMakeLists.txt, both Windows resource scripts and CHANGES.md in step with it.
# It edits files only: rebuild and package afterwards with build.bat --all and
# dist.bat.

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$script:root = $root
Set-Location $root

function Fail([string]$message) {
    [Console]::Error.WriteLine("error: $message")
    exit 1
}

function Read-Utf8([string]$relative) {
    $path = Join-Path $script:root $relative
    return [System.IO.File]::ReadAllText($path, [System.Text.UTF8Encoding]::new($false))
}

function Write-Utf8([string]$relative, [string]$text) {
    $path = Join-Path $script:root $relative
    [System.IO.File]::WriteAllText($path, $text, [System.Text.UTF8Encoding]::new($false))
}

$dryRun = $false
$request = $null
foreach ($arg in $args) {
    $text = [string]$arg
    if ($text -eq '--dry-run') {
        $dryRun = $true
    }
    elseif ($text -eq '-h' -or $text -eq '--help') {
        Write-Output 'usage: release.bat [--dry-run] <version|major|minor|patch>'
        exit 0
    }
    elseif ($text.StartsWith('-')) {
        [Console]::Error.WriteLine("error: unknown option: $text")
        exit 2
    }
    elseif ($null -ne $request) {
        [Console]::Error.WriteLine('usage: release.bat [--dry-run] <version|major|minor|patch>')
        exit 2
    }
    else {
        $request = $text
    }
}
if ($null -eq $request) {
    [Console]::Error.WriteLine('usage: release.bat [--dry-run] <version|major|minor|patch>')
    exit 2
}

$common = Read-Utf8 'src/common.hpp'
$versionMatch = [regex]::Match($common, 'kVersion = "([^"]*)"')
if (-not $versionMatch.Success) {
    Fail 'could not read kVersion from src/common.hpp'
}
$current = $versionMatch.Groups[1].Value

$candidate = $request
if ($request -match '^(?i:major|minor|patch)$') {
    $parts = $current -split '\.'
    if ($parts.Count -ne 3) {
        Fail "current version is not MAJOR.MINOR.PATCH: $current"
    }
    [int]$major = $parts[0]
    [int]$minor = $parts[1]
    [int]$patch = $parts[2]
    switch ($request.ToLowerInvariant()) {
        'major' { $major++; $minor = 0; $patch = 0 }
        'minor' { $minor++; $patch = 0 }
        'patch' { $patch++ }
    }
    $candidate = "$major.$minor.$patch"
}

if ($candidate -notmatch '^[0-9]+\.[0-9]+\.[0-9]+$') {
    Fail "not a version number: $candidate (expected MAJOR.MINOR.PATCH)"
}
if ($candidate -eq $current) {
    Fail "the version is already $candidate"
}

# ----------------------------------------------------------------- changelog
$changes = Read-Utf8 'CHANGES.md'
if ($changes -notmatch '(?m)^## Unreleased\r?$') {
    Fail "CHANGES.md has no '## Unreleased' section"
}
$unreleasedBody = [regex]::Match($changes, '(?ms)^## Unreleased\r?\n(.*?)(?=^## )')
if (-not $unreleasedBody.Success -or $unreleasedBody.Groups[1].Value.Trim() -eq '') {
    Fail 'the Unreleased section is empty; nothing to release'
}

$date = (Get-Date).ToString('yyyy-MM-dd', [System.Globalization.CultureInfo]::InvariantCulture)
$heading = "## $candidate " + [char]0x2014 + " $date"

if ($dryRun) {
    Write-Output "Dry run: Statigen $current -> $candidate ($date)"
    Write-Output '  src/common.hpp  CMakeLists.txt  assets/statigen.rc  assets/statigen-studio.rc'
    Write-Output "  CHANGES.md      Unreleased would become $heading"
    Write-Output 'Nothing written; no build or package run.'
    exit 0
}

$newline = if ($changes.Contains("`r`n")) { "`r`n" } else { "`n" }
$replacement = "## Unreleased$newline$newline$heading"
$changes = ([regex]'(?m)^## Unreleased\r?$').Replace($changes, $replacement, 1)

# ------------------------------------------------------------------- version
$common = [regex]::Replace(
    $common,
    '(constexpr const char\* kVersion = ")[^"]*(")',
    '${1}' + $candidate + '${2}')

$cmake = Read-Utf8 'CMakeLists.txt'
$cmake = [regex]::Replace(
    $cmake,
    '(?m)^project\(statigen VERSION [0-9][0-9.]*',
    'project(statigen VERSION ' + $candidate)

$rcVersion = ($candidate -replace '\.', ',') + ',0'
$rcFiles = @{}
foreach ($rcPath in @('assets/statigen.rc', 'assets/statigen-studio.rc')) {
    $rc = Read-Utf8 $rcPath
    $rc = [regex]::Replace($rc, '(?m)^FILEVERSION .*$', 'FILEVERSION ' + $rcVersion)
    $rc = [regex]::Replace($rc, '(?m)^PRODUCTVERSION .*$', 'PRODUCTVERSION ' + $rcVersion)
    $rc = [regex]::Replace($rc, '("FileVersion", ")[0-9.]*(")', '${1}' + $candidate + '.0${2}')
    $rc = [regex]::Replace($rc, '("ProductVersion", ")[0-9.]*(")', '${1}' + $candidate + '${2}')
    $rcFiles[$rcPath] = $rc
}

# Everything validated and transformed; now write the files.
Write-Utf8 'CHANGES.md' $changes
Write-Utf8 'src/common.hpp' $common
Write-Utf8 'CMakeLists.txt' $cmake
foreach ($rcPath in $rcFiles.Keys) {
    Write-Utf8 $rcPath $rcFiles[$rcPath]
}

Write-Output "Statigen $current -> $candidate ($date)"
Write-Output '  src/common.hpp  CMakeLists.txt  assets/statigen.rc  assets/statigen-studio.rc'
Write-Output "  CHANGES.md      Unreleased is now $heading"
Write-Output 'Release files updated.'
