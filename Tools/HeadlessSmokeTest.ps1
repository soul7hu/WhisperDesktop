#requires -Version 5.1
<#
.SYNOPSIS
  Runs WhisperDesktop's real no-dialog CLI against a local model and audio file.
.DESCRIPTION
  Captures the JSON Lines event stream, verifies a published SRT transcript,
  and checks the CLI's no-overwrite and filesystem-identity protections.
  Model weights are never downloaded or copied by this script.
.EXAMPLE
  .\Tools\HeadlessSmokeTest.ps1 -ExePath .\release\WhisperDesktop.exe -ModelPath "$env:APPDATA\com.pais.handy\models\ggml-medium.bin" -Engine whispercpp-vulkan
.EXAMPLE
  .\Tools\HeadlessSmokeTest.ps1 -ExePath .\release\WhisperDesktop.exe -ModelPath "D:\Models\whisper-large-v3-turbo-persian-Q8_0.gguf" -AudioPath "D:\Audio\persian.mp4" -Engine transcribecpp-vulkan -Language fa
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string] $ExePath,

    [Parameter(Mandatory = $true)]
    [string] $ModelPath,

    [string] $AudioPath = (Join-Path (Split-Path $PSScriptRoot -Parent) 'SampleClips\jfk.wav'),

    [ValidateSet('builtin', 'auto-vulkan', 'whispercpp-vulkan', 'transcribecpp-vulkan')]
    [string] $Engine = 'builtin',

    [ValidatePattern('^[A-Za-z]{2,3}$')]
    [string] $Language = 'en',

    [string] $EvidenceDirectory = (Join-Path $env:TEMP ('WhisperDesktop-headless-smoke-' + [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss'))),

    [ValidateRange(30, 7200)]
    [int] $TimeoutSeconds = 1800,

    [switch] $VerifyReplaceOutput
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function ConvertTo-WindowsArgument([string] $Value) {
    $builder = New-Object System.Text.StringBuilder
    [void] $builder.Append('"')
    $backslashes = 0
    foreach ($character in $Value.ToCharArray()) {
        if ($character -eq [char]92) {
            $backslashes++
            continue
        }
        if ($character -eq [char]34) {
            if ($backslashes -gt 0) {
                [void] $builder.Append(('\' * (2 * $backslashes)))
            }
            [void] $builder.Append('\')
            [void] $builder.Append('"')
            $backslashes = 0
            continue
        }
        if ($backslashes -gt 0) {
            [void] $builder.Append(('\' * $backslashes))
            $backslashes = 0
        }
        [void] $builder.Append($character)
    }
    if ($backslashes -gt 0) {
        [void] $builder.Append(('\' * (2 * $backslashes)))
    }
    [void] $builder.Append('"')
    return $builder.ToString()
}

function Invoke-Headless([string[]] $Arguments, [string] $Name) {
    $start = New-Object System.Diagnostics.ProcessStartInfo
    $start.FileName = $script:ResolvedExe
    $start.WorkingDirectory = $script:ExeDirectory
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.Arguments = (($Arguments | ForEach-Object { ConvertTo-WindowsArgument $_ }) -join ' ')
    $start.StandardOutputEncoding = [System.Text.Encoding]::UTF8
    $start.StandardErrorEncoding = [System.Text.Encoding]::UTF8

    $process = New-Object System.Diagnostics.Process
    $process.StartInfo = $start
    if (-not $process.Start()) {
        throw "Could not start WhisperDesktop for test '$Name'."
    }

    # Drain both streams concurrently so a full stderr pipe cannot deadlock the process.
    $stdoutTask = $process.StandardOutput.ReadToEndAsync()
    $stderrTask = $process.StandardError.ReadToEndAsync()
    $watch = [System.Diagnostics.Stopwatch]::StartNew()
    $windowObserved = $false
    while (-not $process.HasExited) {
        $process.Refresh()
        if ($process.MainWindowHandle -ne [IntPtr]::Zero) {
            $windowObserved = $true
            $windowTitle = $process.MainWindowTitle
            try { $process.Kill() } catch { }
            $process.Dispose()
            throw "Headless CLI unexpectedly created a top-level window ('$windowTitle') during '$Name'."
        }
        if ($watch.Elapsed.TotalSeconds -ge $script:TimeoutSeconds) {
            try { $process.Kill() } catch { }
            $process.Dispose()
            throw "Headless CLI exceeded the $script:TimeoutSeconds-second timeout during '$Name'."
        }
        Start-Sleep -Milliseconds 100
    }
    $process.WaitForExit()
    $stdout = $stdoutTask.GetAwaiter().GetResult()
    $stderr = $stderrTask.GetAwaiter().GetResult()
    $exitCode = $process.ExitCode
    $process.Dispose()

    $stdoutPath = Join-Path $script:EvidenceDirectory ($Name + '.stdout.jsonl')
    $stderrPath = Join-Path $script:EvidenceDirectory ($Name + '.stderr.txt')
    [System.IO.File]::WriteAllText($stdoutPath, $stdout, (New-Object -TypeName System.Text.UTF8Encoding -ArgumentList $false))
    [System.IO.File]::WriteAllText($stderrPath, $stderr, (New-Object -TypeName System.Text.UTF8Encoding -ArgumentList $false))

    $events = @()
    foreach ($line in ($stdout -split '\r?\n')) {
        if ([string]::IsNullOrWhiteSpace($line)) { continue }
        try {
            $events += (ConvertFrom-Json -InputObject $line -ErrorAction Stop)
        }
        catch {
            throw "WhisperDesktop emitted non-JSON stdout during '$Name'. See $stdoutPath. Line: $line"
        }
    }

    return [pscustomobject]@{
        Name = $Name
        ExitCode = $exitCode
        Events = @($events)
        StdoutPath = $stdoutPath
        StderrPath = $stderrPath
    }
}

function Get-ResultEvent($Run) {
    return @($Run.Events | Where-Object { $_.type -eq 'result' } | Select-Object -Last 1)
}


function Assert-NoTemporaryOutputArtifacts([string] $FinalPath, [string] $Name) {
    $directory = Split-Path -Parent $FinalPath
    $pattern = [System.IO.Path]::GetFileName($FinalPath) + '.part.*'
    $staging = @(Get-ChildItem -LiteralPath $directory -Filter $pattern -File -Force -ErrorAction Stop)
    if ($staging.Count -gt 0) {
        $names = ($staging | ForEach-Object { $_.Name }) -join ', '
        throw "Run '$Name' left output staging artifacts: $names"
    }
    $auditWriting = $FinalPath + '.audit.txt.writing'
    if (Test-Path -LiteralPath $auditWriting) {
        throw "Run '$Name' left an audit sidecar writing file: $auditWriting"
    }
}

$script:ResolvedExe = (Resolve-Path -LiteralPath $ExePath).Path
$script:ExeDirectory = Split-Path -Parent $script:ResolvedExe
$script:ResolvedModel = (Resolve-Path -LiteralPath $ModelPath).Path
$script:ResolvedAudio = (Resolve-Path -LiteralPath $AudioPath).Path
$script:EvidenceDirectory = [System.IO.Path]::GetFullPath($EvidenceDirectory)
New-Item -ItemType Directory -Path $script:EvidenceDirectory -Force | Out-Null

$modelExtension = [System.IO.Path]::GetExtension($script:ResolvedModel).ToLowerInvariant()
if ($Engine -eq 'whispercpp-vulkan' -and $modelExtension -ne '.bin') {
    throw 'whispercpp-vulkan requires a classic GGML .bin model.'
}
if ($Engine -eq 'transcribecpp-vulkan' -and $modelExtension -ne '.gguf') {
    throw 'transcribecpp-vulkan requires a GGUF model.'
}

$outputPath = Join-Path $script:EvidenceDirectory 'headless-smoke.srt'
$baseArguments = @(
    '--input', $script:ResolvedAudio,
    '--output', $outputPath,
    '--format', 'srt',
    '--engine', $Engine,
    '--language', $Language,
    '--model', $script:ResolvedModel,
    '--no-vad',
    '--no-audio-verification'
)

Write-Host "Running real headless transcription: engine=$Engine language=$Language"
Write-Host "Audio: $script:ResolvedAudio"
Write-Host "Model: $script:ResolvedModel"
Write-Host "Evidence: $script:EvidenceDirectory"

$mainRun = Invoke-Headless -Arguments $baseArguments -Name 'transcription'
$resultEvents = @(Get-ResultEvent $mainRun)
if ($mainRun.ExitCode -ne 0) {
    throw "Transcription process exited with code $($mainRun.ExitCode). See $($mainRun.StdoutPath) and $($mainRun.StderrPath)."
}
if ($resultEvents.Count -ne 1) {
    throw "Expected exactly one JSON result event; found $($resultEvents.Count). See $($mainRun.StdoutPath)."
}
$result = $resultEvents[0]
if (-not $result.transcriptPublished) {
    throw 'The CLI returned success but did not report transcriptPublished=true.'
}
if (-not ($mainRun.Events | Where-Object { $_.type -eq 'started' })) {
    throw 'The CLI did not emit its started event.'
}
if (-not (Test-Path -LiteralPath $outputPath -PathType Leaf)) {
    throw 'The CLI reported a published transcript, but the output file is missing.'
}

$transcript = [System.IO.File]::ReadAllText($outputPath)
if ([string]::IsNullOrWhiteSpace($transcript)) {
    throw 'The published transcript is empty.'
}
if ($transcript -notmatch '(?m)^\d{2}:\d{2}:\d{2},\d{3}\s+-->\s+\d{2}:\d{2}:\d{2},\d{3}\r?$') {
    throw 'The output is not a valid-looking SubRip transcript (no timestamp cue found).'
}
if ($transcript -notmatch '[\p{L}\p{N}]') {
    throw 'The transcript contains no words or digits.'
}
$transcriptHash = (Get-FileHash -LiteralPath $outputPath -Algorithm SHA256).Hash
Assert-NoTemporaryOutputArtifacts -FinalPath $outputPath -Name 'successful transcription'

# A pre-existing audit sidecar must also survive the no-overwrite conflict.
$auditPath = $outputPath + '.audit.txt'
$auditSentinelCreated = -not (Test-Path -LiteralPath $auditPath)
if ($auditSentinelCreated) {
    [System.IO.File]::WriteAllText($auditPath, 'preserve existing audit sidecar')
}
$auditHashBeforeConflict = (Get-FileHash -LiteralPath $auditPath -Algorithm SHA256).Hash

# Re-running without --replace-output must fail before touching the published file.
$conflictRun = Invoke-Headless -Arguments $baseArguments -Name 'existing-output-conflict'
if ($conflictRun.ExitCode -ne 4) {
    throw "Expected existing-output conflict exit code 4; got $($conflictRun.ExitCode)."
}
$afterConflictHash = (Get-FileHash -LiteralPath $outputPath -Algorithm SHA256).Hash
if ($afterConflictHash -ne $transcriptHash) {
    throw 'The existing transcript changed during the no-overwrite conflict test.'
}
$auditHashAfterConflict = (Get-FileHash -LiteralPath $auditPath -Algorithm SHA256).Hash
if ($auditHashAfterConflict -ne $auditHashBeforeConflict) {
    throw 'The existing audit sidecar changed during the no-overwrite conflict test.'
}
if ($auditSentinelCreated) {
    Remove-Item -LiteralPath $auditPath -Force
}
Assert-NoTemporaryOutputArtifacts -FinalPath $outputPath -Name 'existing-output conflict'

# A hard link to the input audio must be rejected even when replacement was requested.
if (-not ('WhisperDesktopHeadlessNative' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class WhisperDesktopHeadlessNative {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true, EntryPoint = "CreateHardLinkW")]
    public static extern bool CreateHardLink(string newFileName, string existingFileName, IntPtr securityAttributes);
}
'@
}
$hardLinkOutput = Join-Path $script:EvidenceDirectory 'input-hardlink.srt'
if (-not [WhisperDesktopHeadlessNative]::CreateHardLink($hardLinkOutput, $script:ResolvedAudio, [IntPtr]::Zero)) {
    $nativeError = [Runtime.InteropServices.Marshal]::GetLastWin32Error()
    throw "Could not create the NTFS hard-link safety fixture (Win32 error $nativeError)."
}
$hardLinkArguments = @(
    '--input', $script:ResolvedAudio,
    '--output', $hardLinkOutput,
    '--format', 'srt',
    '--engine', $Engine,
    '--language', $Language,
    '--model', $script:ResolvedModel,
    '--no-vad',
    '--no-audio-verification',
    '--replace-output'
)
$hardLinkRun = Invoke-Headless -Arguments $hardLinkArguments -Name 'hard-link-alias-rejected'
if ($hardLinkRun.ExitCode -ne 3) {
    throw "Expected hard-link input/output identity rejection (exit code 3); got $($hardLinkRun.ExitCode)."
}
if ((Get-FileHash -LiteralPath $script:ResolvedAudio -Algorithm SHA256).Hash -ne
    (Get-FileHash -LiteralPath $hardLinkOutput -Algorithm SHA256).Hash) {
    throw 'The hard-link alias test changed the original audio bytes.'
}
Assert-NoTemporaryOutputArtifacts -FinalPath $hardLinkOutput -Name 'hard-link alias rejection'

$replaceRun = $null
if ($VerifyReplaceOutput) {
    $replacePath = Join-Path $script:EvidenceDirectory 'replace-existing.srt'
    [System.IO.File]::WriteAllText($replacePath, 'old transcript must be replaced')
    $replaceArguments = @(
        '--input', $script:ResolvedAudio,
        '--output', $replacePath,
        '--format', 'srt',
        '--engine', $Engine,
        '--language', $Language,
        '--model', $script:ResolvedModel,
        '--no-vad',
        '--no-audio-verification',
        '--replace-output'
    )
    $replaceRun = Invoke-Headless -Arguments $replaceArguments -Name 'replace-existing-output'
    $replaceResult = @(Get-ResultEvent $replaceRun)
    if ($replaceRun.ExitCode -ne 0 -or $replaceResult.Count -ne 1 -or -not $replaceResult[0].transcriptPublished) {
        throw 'The explicit --replace-output run did not publish a transcript successfully.'
    }
    if ([System.IO.File]::ReadAllText($replacePath) -eq 'old transcript must be replaced') {
        throw 'The --replace-output run left the old file unchanged.'
    }
    Assert-NoTemporaryOutputArtifacts -FinalPath $replacePath -Name 'explicit output replacement'
}

$report = [ordered]@{
    schema = 1
    engine = $Engine
    language = $Language
    modelFile = [System.IO.Path]::GetFileName($script:ResolvedModel)
    audioFile = [System.IO.Path]::GetFileName($script:ResolvedAudio)
    executable = $script:ResolvedExe
    processExitCode = $mainRun.ExitCode
    transcriptPublished = [bool]$result.transcriptPublished
    transcriptPath = $outputPath
    transcriptBytes = (Get-Item -LiteralPath $outputPath).Length
    transcriptSha256 = $transcriptHash
    jsonEventTypes = @($mainRun.Events | ForEach-Object { $_.type })
    noOverwriteExitCode = $conflictRun.ExitCode
    noOverwritePreservedSha256 = ($afterConflictHash -eq $transcriptHash)
    noOverwritePreservedAuditSha256 = ($auditHashAfterConflict -eq $auditHashBeforeConflict)
    temporaryArtifactsAbsentAfterSuccess = $true
    temporaryArtifactsAbsentAfterConflict = $true
    temporaryArtifactsAbsentAfterHardLinkRejection = $true
    temporaryArtifactsAbsentAfterReplace = [bool]$VerifyReplaceOutput
    hardLinkAliasExitCode = $hardLinkRun.ExitCode
    hardLinkPreservedInput = $true
    replaceOutputTested = [bool]$VerifyReplaceOutput
    timeoutSeconds = $TimeoutSeconds
    topLevelWindowObserved = $false
    replaceOutputExitCode = if ($null -ne $replaceRun) { $replaceRun.ExitCode } else { $null }
    stdout = $mainRun.StdoutPath
    stderr = $mainRun.StderrPath
}
$reportPath = Join-Path $script:EvidenceDirectory 'headless-smoke-report.json'
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $reportPath -Encoding UTF8

Write-Host ''
Write-Host 'HEADLESS SMOKE PASSED'
Write-Host "Transcript: $outputPath"
Write-Host "SHA-256: $transcriptHash"
Write-Host "Evidence report: $reportPath"
) {
    throw 'The output is not a valid-looking SubRip transcript (no timestamp cue found).'
}
if ($transcript -notmatch '[\p{L}\p{N}]') {
    throw 'The transcript contains no words or digits.'
}
$transcriptHash = (Get-FileHash -LiteralPath $outputPath -Algorithm SHA256).Hash

# Re-running without --replace-output must fail before touching the published file.
$conflictRun = Invoke-Headless -Arguments $baseArguments -Name 'existing-output-conflict'
if ($conflictRun.ExitCode -ne 4) {
    throw "Expected existing-output conflict exit code 4; got $($conflictRun.ExitCode)."
}
$afterConflictHash = (Get-FileHash -LiteralPath $outputPath -Algorithm SHA256).Hash
if ($afterConflictHash -ne $transcriptHash) {
    throw 'The existing transcript changed during the no-overwrite conflict test.'
}

# A hard link to the input audio must be rejected even when replacement was requested.
if (-not ('WhisperDesktopHeadlessNative' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class WhisperDesktopHeadlessNative {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true, EntryPoint = "CreateHardLinkW")]
    public static extern bool CreateHardLink(string newFileName, string existingFileName, IntPtr securityAttributes);
}
'@
}
$hardLinkOutput = Join-Path $script:EvidenceDirectory 'input-hardlink.srt'
if (-not [WhisperDesktopHeadlessNative]::CreateHardLink($hardLinkOutput, $script:ResolvedAudio, [IntPtr]::Zero)) {
    $nativeError = [Runtime.InteropServices.Marshal]::GetLastWin32Error()
    throw "Could not create the NTFS hard-link safety fixture (Win32 error $nativeError)."
}
$hardLinkArguments = @(
    '--input', $script:ResolvedAudio,
    '--output', $hardLinkOutput,
    '--format', 'srt',
    '--engine', $Engine,
    '--language', $Language,
    '--model', $script:ResolvedModel,
    '--no-vad',
    '--no-audio-verification',
    '--replace-output'
)
$hardLinkRun = Invoke-Headless -Arguments $hardLinkArguments -Name 'hard-link-alias-rejected'
if ($hardLinkRun.ExitCode -ne 3) {
    throw "Expected hard-link input/output identity rejection (exit code 3); got $($hardLinkRun.ExitCode)."
}
if ((Get-FileHash -LiteralPath $script:ResolvedAudio -Algorithm SHA256).Hash -ne
    (Get-FileHash -LiteralPath $hardLinkOutput -Algorithm SHA256).Hash) {
    throw 'The hard-link alias test changed the original audio bytes.'
}

$replaceRun = $null
if ($VerifyReplaceOutput) {
    $replacePath = Join-Path $script:EvidenceDirectory 'replace-existing.srt'
    [System.IO.File]::WriteAllText($replacePath, 'old transcript must be replaced')
    $replaceArguments = @(
        '--input', $script:ResolvedAudio,
        '--output', $replacePath,
        '--format', 'srt',
        '--engine', $Engine,
        '--language', $Language,
        '--model', $script:ResolvedModel,
        '--no-vad',
        '--no-audio-verification',
        '--replace-output'
    )
    $replaceRun = Invoke-Headless -Arguments $replaceArguments -Name 'replace-existing-output'
    $replaceResult = @(Get-ResultEvent $replaceRun)
    if ($replaceRun.ExitCode -ne 0 -or $replaceResult.Count -ne 1 -or -not $replaceResult[0].transcriptPublished) {
        throw 'The explicit --replace-output run did not publish a transcript successfully.'
    }
    if ([System.IO.File]::ReadAllText($replacePath) -eq 'old transcript must be replaced') {
        throw 'The --replace-output run left the old file unchanged.'
    }
}

$report = [ordered]@{
    schema = 1
    engine = $Engine
    language = $Language
    modelFile = [System.IO.Path]::GetFileName($script:ResolvedModel)
    audioFile = [System.IO.Path]::GetFileName($script:ResolvedAudio)
    executable = $script:ResolvedExe
    processExitCode = $mainRun.ExitCode
    transcriptPublished = [bool]$result.transcriptPublished
    transcriptPath = $outputPath
    transcriptBytes = (Get-Item -LiteralPath $outputPath).Length
    transcriptSha256 = $transcriptHash
    jsonEventTypes = @($mainRun.Events | ForEach-Object { $_.type })
    noOverwriteExitCode = $conflictRun.ExitCode
    noOverwritePreservedSha256 = ($afterConflictHash -eq $transcriptHash)
    hardLinkAliasExitCode = $hardLinkRun.ExitCode
    hardLinkPreservedInput = $true
    replaceOutputTested = [bool]$VerifyReplaceOutput
    timeoutSeconds = $TimeoutSeconds
    topLevelWindowObserved = $false
    replaceOutputExitCode = if ($null -ne $replaceRun) { $replaceRun.ExitCode } else { $null }
    stdout = $mainRun.StdoutPath
    stderr = $mainRun.StderrPath
}
$reportPath = Join-Path $script:EvidenceDirectory 'headless-smoke-report.json'
$report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $reportPath -Encoding UTF8

Write-Host ''
Write-Host 'HEADLESS SMOKE PASSED'
Write-Host "Transcript: $outputPath"
Write-Host "SHA-256: $transcriptHash"
Write-Host "Evidence report: $reportPath"
