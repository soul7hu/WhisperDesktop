param(
    [string] $RuntimeRoot
)

$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot 'CudaRuntimeVersion.psm1') -Force

if (-not (Test-CudaSafeDllName 'cudart64_12.dll') -or -not (Test-CudaSafeDllName 'api-ms-win-core-libraryloader-l1-2-0.dll')) {
    throw 'Safe CUDA DLL basename validation rejected a valid dependency.'
}
foreach ($unsafeName in @('bad;name.dll', "bad`tname.dll", 'badéname.dll', 'C:\\bad.dll', '.dll', 'bad.txt')) {
    if (Test-CudaSafeDllName $unsafeName) { throw "Unsafe CUDA DLL basename was accepted: $unsafeName" }
}

function Set-TestUInt16([byte[]] $Bytes, [int] $Offset, [uint16] $Value) {
    $raw = [BitConverter]::GetBytes($Value)
    [Array]::Copy($raw, 0, $Bytes, $Offset, $raw.Length)
}

function Set-TestUInt32([byte[]] $Bytes, [int] $Offset, [uint32] $Value) {
    $raw = [BitConverter]::GetBytes($Value)
    [Array]::Copy($raw, 0, $Bytes, $Offset, $raw.Length)
}

function New-TestPeImportFixture([bool] $CrossesSectionBoundary) {
    # Minimal x64 PE32+ with one .rdata section and one static import.
    $bytes = New-Object byte[] 0x410
    [Array]::Copy([Text.Encoding]::ASCII.GetBytes('MZ'), 0, $bytes, 0, 2)
    Set-TestUInt32 $bytes 0x3c 0x80
    [Array]::Copy([Text.Encoding]::ASCII.GetBytes("PE`0`0"), 0, $bytes, 0x80, 4)
    Set-TestUInt16 $bytes 0x84 0x8664
    Set-TestUInt16 $bytes 0x86 1
    Set-TestUInt16 $bytes 0x94 0xF0
    Set-TestUInt16 $bytes 0x96 0x2022

    $optional = 0x98
    Set-TestUInt16 $bytes $optional 0x20b
    Set-TestUInt32 $bytes ($optional + 32) 0x1000
    Set-TestUInt32 $bytes ($optional + 36) 0x200
    Set-TestUInt32 $bytes ($optional + 56) 0x2000
    Set-TestUInt32 $bytes ($optional + 60) 0x200
    Set-TestUInt16 $bytes ($optional + 68) 3
    Set-TestUInt32 $bytes ($optional + 108) 16
    Set-TestUInt32 $bytes ($optional + 120) 0x1000
    Set-TestUInt32 $bytes ($optional + 124) 40

    $section = $optional + 0xF0
    [Array]::Copy([Text.Encoding]::ASCII.GetBytes('.rdata'), 0, $bytes, $section, 6)
    Set-TestUInt32 $bytes ($section + 8) 0x200
    Set-TestUInt32 $bytes ($section + 12) 0x1000
    Set-TestUInt32 $bytes ($section + 16) 0x200
    Set-TestUInt32 $bytes ($section + 20) 0x200
    Set-TestUInt32 $bytes ($section + 36) 0x40000040

    # IMAGE_IMPORT_DESCRIPTOR.Name is at byte 12 in the first 20-byte record.
    Set-TestUInt32 $bytes 0x20c $(if ($CrossesSectionBoundary) { 0x11fe } else { 0x1040 })
    if ($CrossesSectionBoundary) {
        $bytes[0x3fe] = [byte][char]'X'
        $bytes[0x3ff] = [byte][char]'Y'
        $bytes[0x400] = 0 # NUL exists in the file, but outside the section's raw bytes.
    }
    else {
        [Array]::Copy([Text.Encoding]::ASCII.GetBytes("cudart64_12.dll`0"), 0, $bytes, 0x240, 16)
    }
    return ,$bytes
}

function New-TestPeOversizedImportFixture([string] $Path, [bool] $DelayDirectory) {
    $base = New-TestPeImportFixture $false
    $optional = 0x98
    $section = $optional + 0xF0
    $largeSectionSize = [uint32]0x1000200 # 16 MiB + one file-alignment unit
    Set-TestUInt32 $base ($optional + 56) 0x1002000
    Set-TestUInt32 $base ($section + 8) $largeSectionSize
    Set-TestUInt32 $base ($section + 16) $largeSectionSize
    Set-TestUInt32 $base ($section + 20) 0x400
    if ($DelayDirectory) {
        Set-TestUInt32 $base ($optional + 120) 0
        Set-TestUInt32 $base ($optional + 124) 0
        Set-TestUInt32 $base ($optional + 216) 0x1000
        Set-TestUInt32 $base ($optional + 220) 0x1000001
    }
    else {
        Set-TestUInt32 $base ($optional + 124) 0x1000001
    }

    $headers = New-Object byte[] 0x400
    [Array]::Copy($base, 0, $headers, 0, $headers.Length)
    [Array]::Clear($headers, 0x200, 0x200)
    $sectionBytes = New-Object byte[] 0x200
    if (-not $DelayDirectory) {
        [Array]::Copy($base, 0x200, $sectionBytes, 0, $sectionBytes.Length)
    }

    $stream = [IO.File]::Open($Path, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
    try {
        $stream.Write($headers, 0, $headers.Length)
        $stream.Write($sectionBytes, 0, $sectionBytes.Length)
        $stream.SetLength(0x400L + [long]$largeSectionSize)
    }
    finally { $stream.Dispose() }
}

$fixtureDirectory = Join-Path ([IO.Path]::GetTempPath()) ("cuda-pe-bounds-{0}" -f $PID)
New-Item -ItemType Directory -Path $fixtureDirectory -Force | Out-Null
try {
    $validFixture = Join-Path $fixtureDirectory 'valid-import.exe'
    $crossSectionFixture = Join-Path $fixtureDirectory 'cross-section-import.exe'
    $controlFixture = Join-Path $fixtureDirectory 'control-byte-import.exe'
    $semicolonFixture = Join-Path $fixtureDirectory 'semicolon-import.exe'
    $oversizedStaticFixture = Join-Path $fixtureDirectory 'oversized-static-import.exe'
    $oversizedDelayFixture = Join-Path $fixtureDirectory 'oversized-delay-import.exe'
    [IO.File]::WriteAllBytes($validFixture, (New-TestPeImportFixture $false))
    [IO.File]::WriteAllBytes($crossSectionFixture, (New-TestPeImportFixture $true))

    $controlBytes = New-TestPeImportFixture $false
    $controlName = [byte[]]@(0x62, 0x61, 0x64, 0x1f, 0x6e, 0x61, 0x6d, 0x65, 0x2e, 0x64, 0x6c, 0x6c, 0)
    [Array]::Copy($controlName, 0, $controlBytes, 0x240, $controlName.Length)
    [IO.File]::WriteAllBytes($controlFixture, $controlBytes)

    $semicolonBytes = New-TestPeImportFixture $false
    $semicolonName = [Text.Encoding]::ASCII.GetBytes("bad;name.dll`0")
    [Array]::Copy($semicolonName, 0, $semicolonBytes, 0x240, $semicolonName.Length)
    [IO.File]::WriteAllBytes($semicolonFixture, $semicolonBytes)

    New-TestPeOversizedImportFixture $oversizedStaticFixture $false
    New-TestPeOversizedImportFixture $oversizedDelayFixture $true

    $fixtureImports = @(Get-CudaPeImports -Path $validFixture)
    if ($fixtureImports.Count -ne 1 -or $fixtureImports[0].Name -ne 'cudart64_12.dll') {
        throw 'PE import fixture did not produce the expected bounded DLL name.'
    }
    $crossSectionRejected = $false
    try { $null = @(Get-CudaPeImports -Path $crossSectionFixture) }
    catch { $crossSectionRejected = $true }
    if (-not $crossSectionRejected) {
        throw 'PE import name crossing the section raw-data boundary was incorrectly accepted.'
    }
    foreach ($unsafePath in @($controlFixture, $semicolonFixture)) {
        $unsafeRejected = $false
        try { $null = @(Get-CudaPeImports -Path $unsafePath) }
        catch { $unsafeRejected = $true }
        if (-not $unsafeRejected) { throw "Unsafe PE import name was incorrectly accepted: $unsafePath" }
    }
    foreach ($oversizedPath in @($oversizedStaticFixture, $oversizedDelayFixture)) {
        if (-not (Test-CudaPe64File -Path $oversizedPath)) {
            throw "Oversized-directory fixture is not a valid x64 PE: $oversizedPath"
        }
        $oversizedRejected = $false
        try { $null = @(Get-CudaPeImports -Path $oversizedPath) }
        catch { $oversizedRejected = $true }
        if (-not $oversizedRejected) { throw "Oversized PE import directory was incorrectly accepted: $oversizedPath" }
    }
}
finally {
    Remove-Item -LiteralPath $fixtureDirectory -Recurse -Force -ErrorAction SilentlyContinue
}

$cases = @(
    @{ Input = '6.14.11.12040'; Expected = '12.4.0' },
    @{ Input = '6,14,11,1245'; Expected = '12.4.5' },
    @{ Input = '6.14.11.12090'; Expected = '12.9.0' },
    @{ Input = '12.4.131'; Expected = '12.4.131' }
)
foreach ($case in $cases) {
    $actual = ConvertTo-CudaRuntimeVersion -VersionText $case.Input
    if ($actual.ToString() -ne $case.Expected) {
        throw "CUDA version decoding failed: $($case.Input) -> $actual, expected $($case.Expected)"
    }
}

$cuda124 = ConvertTo-CudaRuntimeVersion -VersionText '6.14.11.12040'
$required124 = ConvertTo-CudaRuntimeVersion -VersionText '12.4'
$required129 = ConvertTo-CudaRuntimeVersion -VersionText '12.9'
if (-not (Test-CudaRuntimeVersionAtLeast -Actual $cuda124 -Required $required124)) {
    throw 'CUDA 12.4 runtime was incorrectly rejected against a 12.4 minimum.'
}
if (Test-CudaRuntimeVersionAtLeast -Actual $cuda124 -Required $required129) {
    throw 'CUDA 12.4 runtime was incorrectly accepted against a 12.9 minimum.'
}

if ($RuntimeRoot) {
    foreach ($name in @('cudart64_12.dll', 'cublas64_12.dll', 'cublasLt64_12.dll')) {
        $path = Join-Path $RuntimeRoot $name
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            throw "Required CUDA 12.x runtime DLL is missing: $path"
        }
        $item = Get-Item -LiteralPath $path -Force
        if (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw "CUDA runtime DLL is a reparse point: $path"
        }
        if (-not (Test-CudaPe64File -Path $path)) {
            throw "CUDA runtime DLL is not a valid x64 PE32+ image: $path"
        }
        $version = Get-CudaRuntimeVersionFromFile -Path $path
        if (-not (Test-CudaRuntimeVersionAtLeast -Actual $version -Required $required124)) {
            throw "CUDA runtime DLL $name is older than 12.4: $version"
        }
        $imports = @(Get-CudaPeImports -Path $path)
        if ($imports.Count -eq 0) { throw "CUDA runtime DLL has no readable static/delay import table: $path" }
        foreach ($import in $imports) {
            if (-not (Test-CudaSafeDllName ([string]$import.Name))) {
                throw "CUDA runtime DLL contains an unsafe PE dependency name: $path"
            }
        }
        Write-Output ("{0}: CUDA {1}; x64 PE32+; {2} bytes" -f $name, $version, $item.Length)
        Write-Output ("  static/delay imports inspected: {0}" -f $imports.Count)
    }
}


# The transcribe.cpp external-engine builder must publish its authentication
# sidecar as part of the same create-new transaction as the CLI/build-info.
$builderPath = Join-Path $PSScriptRoot '..\scripts\build-transcribe-cuda-cli.ps1'
$builderText = Get-Content -LiteralPath $builderPath -Raw
$manifestWriterPath = Join-Path $PSScriptRoot 'WriteCudaBackendManifest.ps1'
$manifestWriterText = Get-Content -LiteralPath $manifestWriterPath -Raw
if ($builderText -notmatch '(?s)\[Parameter\(Mandatory\s*=\s*\$true\)\]\s*\[ValidateNotNullOrEmpty\(\)\]\s*\[string\]\$RuntimeRoot') {
    throw 'The transcribe.cpp CUDA CLI builder must require an explicit existing CUDA runtime root.'
}
foreach ($requiredText in @(
    'WriteCudaBackendManifest.ps1',
    'PrebuiltBuildInfo = $nativeBuildInfoPath',
    'PrebuiltBundle = $BundlePath',
    'Executable = $nativeCliPath',
    "RuntimeDlls = @('cudart64_12.dll', 'cublas64_12.dll', 'cublasLt64_12.dll')",
    '$nativeManifestPath = Join-Path $NativeRoot',
    '-ceq $buildInfoHash'
)) {
    if ($builderText -notmatch [regex]::Escape($requiredText)) {
        throw "The transcribe.cpp CUDA CLI builder is missing its manifest-publication contract: $requiredText"
    }
}
if ($builderText.IndexOf('WriteCudaBackendManifest.ps1', [StringComparison]::Ordinal) -lt
    $builderText.IndexOf('[IO.File]::Move($buildInfoPath, $nativeBuildInfoPath)', [StringComparison]::Ordinal)) {
    throw 'The CUDA manifest must be generated only after the new CLI and build-info have been published.'
}
if ($manifestWriterText -notmatch "\[ValidateSet\('whisper\.cpp','transcribe\.cpp'\)\]") {
    throw 'The shared CUDA manifest writer must continue to support both pinned engine families.'
}
Write-Output 'External CUDA manifest-builder wiring checks passed.'

Write-Output 'CUDA runtime version and bounded PE import tests passed.'
