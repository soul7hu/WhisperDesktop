[CmdletBinding()]
param(
    [string]$ManifestPath = (Join-Path $PSScriptRoot '..\.github\upstream-sources.json'),
    [string]$ReportPath = (Join-Path $PSScriptRoot '..\upstream-report.md'),
    [string]$JsonPath = (Join-Path $PSScriptRoot '..\upstream-report.json')
)
$ErrorActionPreference = 'Stop'
$root = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
function Resolve-RepoPath([string] $path) {
    if ([System.IO.Path]::IsPathRooted($path)) { return $path }
    return [System.IO.Path]::GetFullPath((Join-Path $root $path))
}
$manifestFile = Resolve-RepoPath $ManifestPath
$reportFile = Resolve-RepoPath $ReportPath
$jsonFile = Resolve-RepoPath $JsonPath
$manifest = Get-Content -LiteralPath $manifestFile -Raw | ConvertFrom-Json
$headers = @{
    'Accept' = 'application/vnd.github+json'
    'X-GitHub-Api-Version' = '2022-11-28'
    'User-Agent' = 'WhisperDesktop-Upstream-Watcher'
}
if ($env:GH_TOKEN) { $headers.Authorization = "Bearer $env:GH_TOKEN" }
function Invoke-GitHubApi([string] $path) {
    $url = if ($path.StartsWith('https://', [StringComparison]::OrdinalIgnoreCase)) { $path } else { "https://api.github.com/$($path.TrimStart('/'))" }
    return Invoke-RestMethod -Method Get -Uri $url -Headers $headers -TimeoutSec 60
}
$results = [System.Collections.Generic.List[object]]::new()
$failedChecks = 0
foreach ($source in $manifest.sources) {
    $result = [ordered]@{
        id = [string]$source.id
        name = [string]$source.name
        repository = [string]$source.repository
        check = [string]$source.check
        pinned = ''
        latest = ''
        status = 'not-checked'
        actionRequired = $false
        policy = [string]$source.policy
        url = "https://github.com/$($source.repository)"
        changeCount = 0
        codeChangeCount = 0
        changedFiles = @()
        error = ''
    }
    try {
        if ($source.check -eq 'release') {
            $pinnedTag = [string]$source.pinnedTag
            if ($source.pinnedTagFile) {
                $lockPath = Resolve-RepoPath ([string]$source.pinnedTagFile)
                $lock = Get-Content -LiteralPath $lockPath -Raw | ConvertFrom-Json
                $fieldName = [string]$source.pinnedTagField
                $pinnedTag = [string]$lock.$fieldName
            }
            $result.pinned = $pinnedTag
            $latestRelease = Invoke-GitHubApi "repos/$($source.repository)/releases/latest"
            $latestTag = [string]$latestRelease.tag_name
            $result.latest = $latestTag
            $result.url = [string]$latestRelease.html_url
            if ($latestTag -eq $pinnedTag) {
                $result.status = 'up-to-date'
            } elseif ($source.policy -eq 'via-parent') {
                $result.status = 'new-release-through-parent-only'
            } elseif ($source.policy -eq 'reference-only') {
                $result.status = 'new-reference-release'
            } else {
                $result.status = 'new-release-to-review'
                $result.actionRequired = $true
            }
        } elseif ($source.check -eq 'compare') {
            $baseline = [string]$source.baselineSha
            $ref = [string]$source.ref
            $result.pinned = $baseline
            $compareSpec = [Uri]::EscapeDataString($baseline) + '...' + [Uri]::EscapeDataString($ref)
            $comparison = Invoke-GitHubApi "repos/$($source.repository)/compare/$compareSpec"
            $result.latest = [string]$comparison.merge_base_commit.sha
            if ($comparison.commits -and $comparison.commits.Count -gt 0) { $result.latest = [string]$comparison.commits[-1].sha }
            $result.changeCount = [int]$comparison.ahead_by
            $files = @()
            if ($comparison.files) { $files = @($comparison.files) }
            $result.changedFiles = @($files | ForEach-Object { [string]$_.filename } | Select-Object -First 12)
            $prefixes = @()
            if ($source.codePathPrefixes) { $prefixes = @($source.codePathPrefixes) }
            $codeFiles = @($files | Where-Object {
                $fileName = [string]$_.filename
                $matched = $false
                foreach ($prefix in $prefixes) {
                    if ($fileName.StartsWith([string]$prefix, [StringComparison]::OrdinalIgnoreCase)) { $matched = $true; break }
                }
                $matched
            })
            $result.codeChangeCount = $codeFiles.Count
            $result.url = "https://github.com/$($source.repository)/compare/$baseline...$ref"
            if ([int]$comparison.ahead_by -eq 0) {
                $result.status = 'up-to-date'
            } elseif ($codeFiles.Count -gt 0) {
                $result.status = 'code-updates-to-review'
                $result.actionRequired = ($source.policy -eq 'review' -or $source.policy -eq 'candidate')
            } else {
                $result.status = 'docs-or-metadata-only'
            }
        } else {
            throw "Unknown check type '$($source.check)'."
        }
    } catch {
        $failedChecks++
        $result.status = 'check-failed'
        $result.error = $_.Exception.Message
        $result.actionRequired = $false
    }
    $results.Add([PSCustomObject]$result)
}
$actionable = @($results | Where-Object { $_.actionRequired })
$summary = [ordered]@{
    generatedUtc = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ssZ')
    actionableCount = $actionable.Count
    failedChecks = $failedChecks
    results = @($results)
}
$markdown = [System.Collections.Generic.List[string]]::new()
$markdown.Add('# WhisperDesktop upstream update report')
$markdown.Add('')
$markdown.Add("Checked: $($summary.generatedUtc)")
$markdown.Add('')
$markdown.Add('| Source | Pinned | Latest upstream | Result |')
$markdown.Add('|---|---|---|---|')
foreach ($item in $results) {
    $link = "[$($item.name)]($($item.url))"
    $pinned = ([string]$item.pinned).Replace('|', '\|')
    $latest = ([string]$item.latest).Replace('|', '\|')
    $status = ([string]$item.status).Replace('|', '\|')
    $markdown.Add("| $link | $pinned | $latest | $status |")
}
$markdown.Add('')
$markdown.Add("Actionable items: **$($actionable.Count)**")
$markdown.Add("Checks that failed: **$failedChecks**")
$markdown.Add('')
foreach ($item in $results) {
    if ($item.actionRequired -or $item.status -eq 'docs-or-metadata-only' -or $item.status -eq 'new-release-through-parent-only' -or $item.status -eq 'check-failed') {
        $markdown.Add("## $($item.name)")
        $markdown.Add('')
        $markdown.Add("Repository: https://github.com/$($item.repository)")
        $markdown.Add("Pinned: $($item.pinned)")
        $markdown.Add("Latest: $($item.latest)")
        $markdown.Add("Result: $($item.status)")
        if ($item.changeCount -gt 0) {
            $markdown.Add("Commits ahead: $($item.changeCount)")
            $markdown.Add("Relevant code-path changes: $($item.codeChangeCount)")
        }
        if ($item.changedFiles.Count -gt 0) {
            $markdown.Add('Changed paths (first 12):')
            foreach ($path in $item.changedFiles) { $markdown.Add("- $path") }
        }
        if ($item.error) { $markdown.Add("Check error: $($item.error)") }
        $markdown.Add('')
    }
}
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $reportFile), (Split-Path -Parent $jsonFile) | Out-Null
$markdown -join [Environment]::NewLine | Set-Content -LiteralPath $reportFile -Encoding utf8
$summary | ConvertTo-Json -Depth 20 | Set-Content -LiteralPath $jsonFile -Encoding utf8
if ($env:GITHUB_OUTPUT) {
    "hasActionableUpdates=$($actionable.Count -gt 0)" | Add-Content -LiteralPath $env:GITHUB_OUTPUT
    "failedChecks=$failedChecks" | Add-Content -LiteralPath $env:GITHUB_OUTPUT
}
Write-Host "Wrote report: $reportFile"
Write-Host "Wrote JSON: $jsonFile"
Write-Host "Actionable upstream items: $($actionable.Count)"
Write-Host "Failed source checks: $failedChecks"
if ($failedChecks -gt 0) { exit 1 }
