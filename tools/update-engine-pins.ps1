[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('whisper.cpp', 'transcribe.cpp', 'onnxruntime', 'silero-vad')]
    [string]$Source
)
$ErrorActionPreference = 'Stop'
$root = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$manifestPath = Join-Path $root '.github\upstream-sources.json'
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
$headers = @{
    'Accept' = 'application/vnd.github+json'
    'X-GitHub-Api-Version' = '2022-11-28'
    'User-Agent' = 'WhisperDesktop-Upstream-Pin-Updater'
}
if ($env:GH_TOKEN) { $headers.Authorization = "Bearer $env:GH_TOKEN" }
function Get-GitHubApi([string]$path) {
    return Invoke-RestMethod -Uri "https://api.github.com/$path" -Headers $headers -TimeoutSec 60
}
function Find-Source([string]$id) {
    $entry = $manifest.sources | Where-Object { $_.id -eq $id } | Select-Object -First 1
    if (!$entry) { throw "Source entry '$id' is missing from upstream-sources.json." }
    return $entry
}
switch ($Source) {
    'whisper.cpp' {
        $pin = $manifest.buildPins.whisperCpp
        $release = Get-GitHubApi "repos/$($pin.repository)/releases/latest"
        $tag = [string]$release.tag_name
        $commit = Get-GitHubApi "repos/$($pin.repository)/commits/$tag"
        $pin.tag = $tag
        $pin.commit = [string]$commit.sha
        $releaseEntry = Find-Source 'whispercpp-release'
        $releaseEntry.pinnedTag = $tag
        $releaseEntry.pinnedSha = [string]$commit.sha
        $branchEntry = Find-Source 'whispercpp-mainline'
        $branchEntry.baselineSha = [string]$commit.sha
        Write-Host "Selected whisper.cpp stable release $tag ($($commit.sha))."
    }
    'transcribe.cpp' {
        $pin = $manifest.buildPins.transcribeCpp
        $commit = Get-GitHubApi "repos/$($pin.repository)/commits/$($pin.branch)"
        $pin.commit = [string]$commit.sha
        $entry = Find-Source 'transcribe-cpp'
        $entry.baselineSha = [string]$commit.sha
        Write-Host "Selected transcribe.cpp $($pin.branch) head $($commit.sha)."
    }
    'onnxruntime' {
        $pin = $manifest.buildPins.onnxRuntime
        $release = Get-GitHubApi "repos/$($pin.repository)/releases/latest"
        $tag = [string]$release.tag_name
        $version = $tag -replace '^v', ''
        $assetName = "onnxruntime-win-x64-$version.zip"
        $asset = $release.assets | Where-Object { $_.name -ceq $assetName } | Select-Object -First 1
        if (!$asset) { throw "The latest ONNX Runtime release does not contain $assetName." }
        $digest = [string]$asset.digest
        if (!$digest.StartsWith('sha256:', [StringComparison]::OrdinalIgnoreCase) -or $digest.Length -ne 71) {
            throw "The latest ONNX Runtime package has no published SHA-256 digest. The pin was not changed."
        }
        $pin.version = $version
        $pin.asset = $assetName
        $pin.assetSizeBytes = [long]$asset.size
        $pin.sha256 = $digest.Substring(7).ToLowerInvariant()
        $entry = Find-Source 'onnx-runtime'
        $entry.pinnedTag = $tag
        Write-Host "Selected ONNX Runtime $tag ($assetName)."
    }
    'silero-vad' {
        $pin = $manifest.buildPins.sileroVad
        $release = Get-GitHubApi "repos/$($pin.repository)/releases/latest"
        $tag = [string]$release.tag_name
        $url = "https://raw.githubusercontent.com/$($pin.repository)/$tag/$($pin.modelPath)"
        $tempPath = [System.IO.Path]::GetTempFileName()
        try {
            Invoke-WebRequest -Uri $url -OutFile $tempPath -Headers @{ 'User-Agent' = 'WhisperDesktop-Silero-Pin-Updater' }
            if ((Get-Item -LiteralPath $tempPath).Length -lt 10000) { throw 'Downloaded Silero VAD model is unexpectedly small.' }
            $hash = (Get-FileHash -LiteralPath $tempPath -Algorithm SHA256).Hash.ToLowerInvariant()
        } finally {
            Remove-Item -LiteralPath $tempPath -Force -ErrorAction SilentlyContinue
        }
        $pin.tag = $tag
        $pin.sha256 = $hash
        $entry = Find-Source 'silero-vad'
        $entry.pinnedTag = $tag
        Write-Host "Selected Silero VAD $tag with model SHA-256 $hash."
    }
}
$json = ($manifest | ConvertTo-Json -Depth 30) + [Environment]::NewLine
$encoding = [System.Text.UTF8Encoding]::new($false)
[System.IO.File]::WriteAllText($manifestPath, $json, $encoding)
Write-Host "Updated $manifestPath"
Write-Host 'Only the exact pin was changed. No source code was merged and no model was added to the package.'
