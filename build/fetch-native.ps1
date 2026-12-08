#requires -Version 7.0
<#
.SYNOPSIS
    Fetch x64 Windows native decoder DLLs for Right Click PNG.

.DESCRIPTION
    Bootstraps vcpkg into build/vcpkg/ if absent, reads the repo-root vcpkg.json
    manifest (libwebp, libavif, libheif, libspng, libjpeg-turbo), builds the
    x64-windows triplet (dynamic CRT / /MD), then copies every .dll from the
    vcpkg installed tree into build/native/.

    Running this end-to-end from a cold machine takes 30-60 minutes the first
    time (libheif pulls in libde265 + x265 + aom/dav1d). Subsequent runs are
    near-instant if build/vcpkg/ is retained.

.PARAMETER Clean
    Remove build/native/ before copying.
#>
[CmdletBinding()]
param(
    [switch]$Clean
)

$ErrorActionPreference = 'Stop'
$repoRoot = Resolve-Path (Join-Path $PSScriptRoot '..')
$vcpkgDir = Join-Path $repoRoot 'build/vcpkg'
$nativeDir = Join-Path $repoRoot 'build/native'

Write-Host "==> repo root: $repoRoot"
Write-Host "==> vcpkg dir: $vcpkgDir"
Write-Host "==> native dir: $nativeDir"

# vcpkg is pinned. The manifest has no builtin-baseline, so the checkout decides every
# port version. This is the commit (2026-04-21) the shipped decoder DLLs were built from.
# An unpinned clone broke CI on 2026-12-08 (libavif failed its pkg-config check) and had
# quietly dropped libde265 from the libheif plan. Bump it on purpose, then re-test decode.
$vcpkgCommit = 'e6926402d7367ead53eb84660b3e5be1d9791e21'

if (-not (Test-Path $vcpkgDir)) {
    Write-Host "==> fetching vcpkg at $vcpkgCommit..."
    git init --quiet $vcpkgDir
    git -C $vcpkgDir remote add origin https://github.com/microsoft/vcpkg.git
    git -C $vcpkgDir fetch --quiet --depth 1 origin $vcpkgCommit
    if ($LASTEXITCODE -ne 0) { throw "vcpkg fetch failed" }
    git -C $vcpkgDir checkout --quiet FETCH_HEAD
    if ($LASTEXITCODE -ne 0) { throw "vcpkg checkout failed" }
    Write-Host "==> bootstrapping vcpkg..."
    & (Join-Path $vcpkgDir 'bootstrap-vcpkg.bat') -disableMetrics
    if ($LASTEXITCODE -ne 0) { throw "vcpkg bootstrap failed" }
} else {
    Write-Host "==> vcpkg already present, skipping bootstrap"
    $present = git -C $vcpkgDir rev-parse HEAD 2>$null
    if ($present -ne $vcpkgCommit) {
        Write-Warning "build/vcpkg is at $present, not the pinned $vcpkgCommit. Decoder versions may differ from the shipped build."
    }
}

$vcpkgExe = Join-Path $vcpkgDir 'vcpkg.exe'
if (-not (Test-Path $vcpkgExe)) { throw "vcpkg.exe not found at $vcpkgExe" }

Push-Location $repoRoot
try {
    Write-Host "==> installing decoder libraries (x64-windows)..."
    & $vcpkgExe install --triplet x64-windows --x-manifest-root=$repoRoot
    if ($LASTEXITCODE -ne 0) { throw "vcpkg install failed" }
} finally {
    Pop-Location
}

if ($Clean -and (Test-Path $nativeDir)) {
    Write-Host "==> cleaning $nativeDir"
    Get-ChildItem $nativeDir -Include '*.dll','*.pdb' -Recurse | Remove-Item -Force
}

if (-not (Test-Path $nativeDir)) { New-Item -ItemType Directory -Path $nativeDir | Out-Null }

# vcpkg manifest mode installs into <manifest-root>/vcpkg_installed/<triplet>/
$binDir = Join-Path $repoRoot 'vcpkg_installed/x64-windows/bin'
if (-not (Test-Path $binDir)) { throw "expected vcpkg bin dir missing: $binDir" }

# Reject any GPL-licensed DLLs that might leak in via a default-feature change.
$gplDenylist = @('libx265.dll', 'x265.dll', 'libx264.dll', 'x264.dll')

Write-Host "==> copying DLLs from $binDir to $nativeDir"
Get-ChildItem $binDir -Filter '*.dll' | ForEach-Object {
    if ($gplDenylist -contains $_.Name.ToLowerInvariant()) {
        Write-Warning "skipping GPL-licensed DLL: $($_.Name) — check vcpkg.json features to eliminate it upstream"
        return
    }
    Copy-Item $_.FullName (Join-Path $nativeDir $_.Name) -Force
    Write-Host "    $($_.Name)"
}

# Sanity check: all five top-level DLLs present.
$expected = @('libwebp.dll', 'avif.dll', 'heif.dll', 'spng.dll', 'turbojpeg.dll')
$missing = @()
foreach ($name in $expected) {
    $primary = Join-Path $nativeDir $name
    if (Test-Path $primary) { continue }
    # Some distros ship with alternate naming (webp.dll, libavif.dll). Accept either.
    $alt = Get-ChildItem $nativeDir -Filter "*$($name -replace '^lib|\.dll$','')*" -File | Select-Object -First 1
    if (-not $alt) { $missing += $name }
}
if ($missing.Count -gt 0) {
    Write-Warning "missing expected DLLs (check vcpkg naming conventions): $($missing -join ', ')"
}

Write-Host ""
Write-Host "==> done. Native DLLs in build/native/:"
Get-ChildItem $nativeDir -Filter '*.dll' | Format-Table Name, Length
