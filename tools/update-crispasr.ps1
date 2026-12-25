#requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Version
)

$ErrorActionPreference = 'Stop'

$versionNumber = $Version.Trim()
if ($versionNumber.StartsWith('v', [StringComparison]::OrdinalIgnoreCase)) {
    $versionNumber = $versionNumber.Substring(1)
}
$versionParts = $versionNumber.Split('.')
if ($versionParts.Length -ne 3) { throw 'Use a stable semantic version such as v0.8.62.' }
foreach ($part in $versionParts) {
    $parsedPart = 0
    if (-not [int]::TryParse($part, [ref]$parsedPart)) { throw 'Use a stable semantic version such as v0.8.62.' }
}

$repository = 'CrispStrobe/CrispASR'
$assetName = 'crispasr-windows-x86_64-vulkan.zip'
$tag = "v$versionNumber"
$headers = @{
    'Accept' = 'application/vnd.github+json'
    'User-Agent' = 'WhisperDesktop-CrispASR-Updater'
}
$releaseUrl = "https://api.github.com/repos/$repository/releases/tags/$tag"
$release = Invoke-RestMethod -Uri $releaseUrl -Headers $headers

if ($release.draft -or $release.prerelease) {
    throw "CrispASR release '$tag' is a draft or prerelease. Pin a published stable release instead."
}
$asset = $release.assets | Where-Object { $_.name -ceq $assetName } | Select-Object -First 1
if (!$asset) {
    throw "Release '$tag' does not contain the required '$assetName' package. Do not silently switch to CPU or CUDA."
}

$digest = [string]$asset.digest
if (!$digest.StartsWith('sha256:', [StringComparison]::OrdinalIgnoreCase) -or $digest.Length -ne 71 -or $digest.Substring(7) -match '[^0-9a-fA-F]') {
    throw "GitHub did not publish a valid SHA-256 digest for '$assetName' in release '$tag'. The lock file was not changed."
}
if ([string]$release.tag_name -ne $tag) { throw 'GitHub returned a different release tag than requested.' }

$lock = [ordered]@{
    schemaVersion = 1
    repository = $repository
    version = $versionNumber
    tag = [string]$release.tag_name
    asset = $assetName
    assetSizeBytes = [long]$asset.size
    sha256 = $digest.Substring(7).ToLowerInvariant()
    architecture = 'windows-x86_64'
    gpuBackend = 'Vulkan'
}

$lockPath = Join-Path $PSScriptRoot '..\.github\crispasr.lock.json'
$lockPath = [System.IO.Path]::GetFullPath($lockPath)
$lockJson = ($lock | ConvertTo-Json -Depth 4) + [Environment]::NewLine
$utf8NoBom = [System.Text.UTF8Encoding]::new($false)
[System.IO.File]::WriteAllText($lockPath, $lockJson, $utf8NoBom)

Write-Host "Updated CrispASR pin to $($lock.tag)"
Write-Host "Asset: $($lock.asset) ($($lock.assetSizeBytes) bytes)"
Write-Host "SHA-256: $($lock.sha256)"
Write-Host ''
Write-Host 'Next: review .github/crispasr.lock.json, commit it, and run the test-branch workflow.'
