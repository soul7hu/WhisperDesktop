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

function New-TestPeExportFixture([bool] $CrossesSectionBoundary) {
    # Minimal x64 PE32+ with one named export; the negative fixture places
    # its NUL terminator in the file overlay, beyond the section's raw bytes.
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
    Set-TestUInt32 $bytes ($optional + 60) 0x200
    Set-TestUInt32 $bytes ($optional + 108) 16
    Set-TestUInt32 $bytes ($optional + 112) 0x1000
    Set-TestUInt32 $bytes ($optional + 116) 40

    $section = $optional + 0xF0
    [Array]::Copy([Text.Encoding]::ASCII.GetBytes('.rdata'), 0, $bytes, $section, 6)
    Set-TestUInt32 $bytes ($section + 8) 0x200
    Set-TestUInt32 $bytes ($section + 12) 0x1000
    Set-TestUInt32 $bytes ($section + 16) 0x200
    Set-TestUInt32 $bytes ($section + 20) 0x200

    # IMAGE_EXPORT_DIRECTORY: one function, one name, one ordinal entry.
    Set-TestUInt32 $bytes 0x210 1
    Set-TestUInt32 $bytes 0x214 1
    Set-TestUInt32 $bytes 0x218 1
    Set-TestUInt32 $bytes 0x21c 0x1040
    Set-TestUInt32 $bytes 0x220 0x1044
    Set-TestUInt32 $bytes 0x224 0x1048
    Set-TestUInt32 $bytes 0x240 0x1050
    Set-TestUInt32 $bytes 0x244 $(if ($CrossesSectionBoundary) { 0x11ff } else { 0x1060 })
    Set-TestUInt16 $bytes 0x248 0
    if ($CrossesSectionBoundary) {
        $bytes[0x3ff] = [byte][char]'X'
        $bytes[0x400] = 0
    }
    else {
        [Array]::Copy([Text.Encoding]::ASCII.GetBytes("test_export`0"), 0, $bytes, 0x260, 12)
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
    $validExportFixture = Join-Path $fixtureDirectory 'valid-export.exe'
    $crossSectionExportFixture = Join-Path $fixtureDirectory 'cross-section-export.exe'
    $controlFixture = Join-Path $fixtureDirectory 'control-byte-import.exe'
    $semicolonFixture = Join-Path $fixtureDirectory 'semicolon-import.exe'
    $oversizedStaticFixture = Join-Path $fixtureDirectory 'oversized-static-import.exe'
    $oversizedDelayFixture = Join-Path $fixtureDirectory 'oversized-delay-import.exe'
    [IO.File]::WriteAllBytes($validFixture, (New-TestPeImportFixture $false))
    [IO.File]::WriteAllBytes($crossSectionFixture, (New-TestPeImportFixture $true))
    [IO.File]::WriteAllBytes($validExportFixture, (New-TestPeExportFixture $false))
    [IO.File]::WriteAllBytes($crossSectionExportFixture, (New-TestPeExportFixture $true))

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
    $fixtureExports = @(Get-CudaPeExportNames -Path $validExportFixture)
    if ($fixtureExports.Count -ne 1 -or $fixtureExports[0] -ne 'test_export') {
        throw 'PE export fixture did not produce the expected bounded export name.'
    }
    $crossSectionExportRejected = $false
    try { $null = @(Get-CudaPeExportNames -Path $crossSectionExportFixture) }
    catch { $crossSectionExportRejected = $true }
    if (-not $crossSectionExportRejected) {
        throw 'PE export name crossing the section raw-data boundary was incorrectly accepted.'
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
    $runtimeInventory = @(Get-CudaRuntimeDllInventory -Root $RuntimeRoot)
    foreach ($name in @('cudart64_12.dll', 'cublas64_12.dll', 'cublasLt64_12.dll')) {
        $matches = @($runtimeInventory | Where-Object { $_.Name -ieq $name })
        if ($matches.Count -ne 1) {
            throw "Expected exactly one $name in the selected CUDA runtime root (including its Toolkit bin directory); found $($matches.Count): $RuntimeRoot"
        }
        $path = $matches[0].FullName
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


# Runtime inventory must mirror the native resolver's bounded recursive scan,
# prefer Toolkit bin when the selected root has no direct DLLs, and never follow
# reparse-point directories.
$inventoryRoot = Join-Path ([IO.Path]::GetTempPath()) ("cuda-runtime-inventory-{0}-{1}" -f $PID, [Guid]::NewGuid().ToString('N'))
$inventoryTarget = Join-Path ([IO.Path]::GetTempPath()) ("cuda-runtime-target-{0}-{1}" -f $PID, [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path (Join-Path $inventoryRoot 'bin\nested') -Force | Out-Null
New-Item -ItemType Directory -Path $inventoryTarget -Force | Out-Null
try {
    $nestedRuntimeDll = Join-Path $inventoryRoot 'bin\nested\cudart64_12.dll'
    [IO.File]::WriteAllBytes($nestedRuntimeDll, [byte[]]@(0x4D, 0x5A))
    [IO.File]::WriteAllBytes((Join-Path $inventoryTarget 'junction-only.dll'), [byte[]]@(0x4D, 0x5A))
    $inventory = @(Get-CudaRuntimeDllInventory -Root $inventoryRoot)
    if ($inventory.Count -ne 1 -or $inventory[0].FullName -cne $nestedRuntimeDll) {
        throw 'Recursive CUDA runtime inventory did not select the Toolkit bin tree exactly.'
    }
    $duplicateDirectory = Join-Path $inventoryRoot 'bin\duplicate'
    New-Item -ItemType Directory -Path $duplicateDirectory -Force | Out-Null
    [IO.File]::WriteAllBytes((Join-Path $duplicateDirectory 'cudart64_12.dll'), [byte[]]@(0x4D, 0x5A))
    $inventory = @(Get-CudaRuntimeDllInventory -Root $inventoryRoot)
    if (@($inventory | Where-Object { $_.Name -ieq 'cudart64_12.dll' }).Count -ne 2) {
        throw 'Recursive CUDA runtime inventory collapsed duplicate DLL basenames instead of exposing ambiguity.'
    }

    $junctionPath = Join-Path $inventoryRoot 'bin\linked-runtime'
    $junctionOutput = & $env:ComSpec /d /c "mklink /J `"$junctionPath`" `"$inventoryTarget`"" 2>&1
    if ($LASTEXITCODE -eq 0) {
        $inventory = @(Get-CudaRuntimeDllInventory -Root $inventoryRoot)
        if ($inventory.Name -contains 'junction-only.dll') {
            throw 'Recursive CUDA runtime inventory followed a reparse-point directory.'
        }
        Write-Output 'PASS: reparse-point runtime directories are not followed.'
    }
    else {
        Write-Warning 'SKIP: this Windows account could not create a temporary junction; reparse-point traversal test was not executable.'
    }

    $deepPath = Join-Path $inventoryRoot 'bin'
    for ($depth = 1; $depth -le 11; $depth++) {
        $deepPath = Join-Path $deepPath ("d{0}" -f $depth)
        New-Item -ItemType Directory -Path $deepPath -Force | Out-Null
    }
    [IO.File]::WriteAllBytes((Join-Path $deepPath 'too-deep.dll'), [byte[]]@(0x4D, 0x5A))
    $depthRejected = $false
    try { $null = @(Get-CudaRuntimeDllInventory -Root $inventoryRoot) }
    catch { $depthRejected = $true }
    if (-not $depthRejected) { throw 'Recursive CUDA runtime inventory accepted a tree deeper than 10 levels.' }
    Write-Output 'PASS: recursive CUDA runtime inventory enforces its depth bound.'
}
finally {
    Remove-Item -LiteralPath $inventoryRoot -Recurse -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $inventoryTarget -Recurse -Force -ErrorAction SilentlyContinue
}

# Confirm same-directory File.Move refuses an existing destination and leaves
# both files intact; a competing manifest must never be overwritten.
$atomicFixtureDirectory = Join-Path ([IO.Path]::GetTempPath()) ("cuda-manifest-publish-{0}-{1}" -f $PID, [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $atomicFixtureDirectory -Force | Out-Null
try {
    $existingManifest = Join-Path $atomicFixtureDirectory 'cuda-backend.manifest'
    $candidateManifest = Join-Path $atomicFixtureDirectory 'cuda-backend.manifest.candidate.tmp'
    [IO.File]::WriteAllText($existingManifest, 'pre-existing-manifest')
    [IO.File]::WriteAllText($candidateManifest, 'new-manifest')
    $moveRejected = $false
    try { [IO.File]::Move($candidateManifest, $existingManifest) }
    catch { $moveRejected = $true }
    if (-not $moveRejected -or
        [IO.File]::ReadAllText($existingManifest) -cne 'pre-existing-manifest' -or
        -not (Test-Path -LiteralPath $candidateManifest -PathType Leaf)) {
        throw 'Atomic manifest publication overwrote or consumed a competing destination.'
    }
}
finally {
    Remove-Item -LiteralPath $atomicFixtureDirectory -Recurse -Force -ErrorAction SilentlyContinue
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
if ($builderText -notmatch '\[switch\]\$SkipCudaDeviceProbe' -or
    $builderText -notmatch '\$SkipCudaDeviceProbe\s*\)\s*\{\s*Write-Host ''CUDA device initialization was intentionally skipped') {
    throw 'The transcribe.cpp CUDA builder must support a GPU-less hosted runner without treating missing physical hardware as a build failure.'
}
foreach ($requiredText in @(
    'WriteCudaBackendManifest.ps1',
    'PrebuiltBuildInfo = $nativeBuildInfoPath',
    'PrebuiltBundle = $BundlePath',
    'Executable = $nativeCliPath',
    "RuntimeDlls = @('cudart64_12.dll', 'cublas64_12.dll', 'cublasLt64_12.dll')",
    '$nativeManifestPath = Join-Path $NativeRoot',
    '-ceq $buildInfoHash',
    '$nativeCliPublished = $true',
    '$nativeBuildInfoPublished = $true',
    '$nativeCliPublished -and (Test-Path -LiteralPath $nativeCliPath',
    '$nativeBuildInfoPublished -and (Test-Path -LiteralPath $nativeBuildInfoPath'
)) {
    if ($builderText -notmatch [regex]::Escape($requiredText)) {
        throw "The transcribe.cpp CUDA CLI builder is missing its manifest-publication contract: $requiredText"
    }
}
if ($builderText.IndexOf('WriteCudaBackendManifest.ps1', [StringComparison]::Ordinal) -lt
    $builderText.IndexOf('[IO.File]::Move($buildInfoPath, $nativeBuildInfoPath)', [StringComparison]::Ordinal)) {
    throw 'The CUDA manifest must be generated only after the new CLI and build-info have been published.'
}
if ($builderText -notmatch '\bGet-CudaPeExportNames\b' -or
    $builderText -notmatch '\$requiredExports\s*=' -or
    (Get-Content -LiteralPath (Join-Path $PSScriptRoot 'CudaRuntimeVersion.psm1') -Raw) -notmatch 'function Get-CudaPeExportNames') {
    throw 'The transcribe.cpp builder must read named exports directly from the PE export table and require the native API exports.'
}
if ($manifestWriterText -notmatch "\[ValidateSet\('whisper\.cpp','transcribe\.cpp'\)\]") {
    throw 'The shared CUDA manifest writer must continue to support both pinned engine families.'
}
if ($manifestWriterText -notmatch '\[string\[\]\]\$runtimeMatches' -or
    $manifestWriterText -match '\$matches\[0\]') {
    throw 'The CUDA manifest writer must preserve a single runtime DLL candidate as a one-element string array.'
}
if ($builderText -notmatch '\[string\]::IsNullOrWhiteSpace\(\$RuntimeRoot\)\s+-or\s+-not \(Test-Path -LiteralPath \$RuntimeRoot -PathType Container\)') {
    throw 'The transcribe.cpp CUDA CLI builder must reject a missing runtime folder before starting the build.'
}
if ($builderText -notmatch 'Get-CudaRuntimeDllInventory -Root \$RuntimeRoot' -or
    $manifestWriterText -notmatch 'Get-CudaRuntimeDllInventory -Root \$runtimeRootPath') {
    throw 'Both CUDA manifest/build paths must use the same bounded, reparse-safe runtime DLL inventory.'
}
if ($manifestWriterText -notmatch '\[System\.IO\.File\]::Move\(\$manifestTempPath, \$manifestPath\)' -or
    $manifestWriterText -notmatch '\$manifestTempPath = "\$manifestPath\.\$PID\.\$\(\[Guid\]::NewGuid\(\)\.ToString\(''N''\)\)\.tmp"' -or
    $manifestWriterText -notmatch '\$manifestTempCreated = \$true' -or
    $manifestWriterText -notmatch '\$manifestTempCreated -and -not \$manifestPublished') {
    throw 'The CUDA manifest writer must atomically publish from a unique create-new temporary file.'
}
if ($manifestWriterText -notmatch '\$expectedManifestPath = Join-Path \$applicationDirectory' -or
    $manifestWriterText -notmatch 'cuda-backend\.manifest must be published beside the authenticated executable' -or
    $manifestWriterText -notmatch 'The CUDA executable must be a regular file, not a reparse point') {
    throw 'The manifest writer must enforce the application sidecar location and reject reparse-point executables.'
}
$tempOpenIndex = $manifestWriterText.IndexOf('[System.IO.File]::Open($manifestTempPath, [System.IO.FileMode]::CreateNew', [StringComparison]::Ordinal)
$tempOwnedIndex = $manifestWriterText.IndexOf('$manifestTempCreated = $true', [StringComparison]::Ordinal)
$manifestMoveIndex = $manifestWriterText.IndexOf('[System.IO.File]::Move($manifestTempPath, $manifestPath)', [StringComparison]::Ordinal)
if ($tempOpenIndex -lt 0 -or $tempOwnedIndex -le $tempOpenIndex -or $manifestMoveIndex -le $tempOwnedIndex) {
    throw 'The manifest temp ownership flag must be set only after create-new succeeds and before final publication.'
}
if ($builderText -match '\$manifestFields\[' -or $builderText -match '\[IO\.File\]::Delete\(\$nativeManifestPath\)') {
    throw 'The CUDA CLI builder must never delete a manifest it did not create; a competing writer may own that path.'
}
$headlessHostPath = Join-Path $PSScriptRoot '..\Examples\WhisperDesktop\HeadlessCommandLineHost.h'
$headlessHostText = Get-Content -LiteralPath $headlessHostPath -Raw
foreach ($setting in @(
    'classicCudaEngineRoot = asWide( appState.stringLoad( L"whisperCppCudaEngineRoot" ) )',
    'ggufCudaEngineRoot = asWide( appState.stringLoad( L"transcribeCppCudaEngineRoot" ) )'
)) {
    if ($headlessHostText -notmatch [regex]::Escape($setting)) {
        throw "Headless execution is missing persisted external CUDA engine setting: $setting"
    }
}
$dialogPath = Join-Path $PSScriptRoot '..\Examples\WhisperDesktop\TranscribeDlg.cpp'
$dialogText = Get-Content -LiteralPath $dialogPath -Raw
foreach ($requiredText in @(
    'appState.stringStore( L"cudaToolkitRoot", cudaRoot )',
    'appState.stringStore( engineRootKey(), cudaEngineRoot )',
    'executionConfiguration.classicCudaEngineRoot',
    'executionConfiguration.ggufCudaEngineRoot',
    'whisperCppCudaEngineRoot',
    'transcribeCppCudaEngineRoot',
    'cuda-backend.manifest'
)) {
    if ($dialogText -notmatch [regex]::Escape($requiredText)) {
        throw "The CUDA options/readiness/job configuration UI is missing external engine wiring: $requiredText"
    }
}
$runtimeProbePath = Join-Path $PSScriptRoot '..\Examples\WhisperDesktop\EngineJobRuntimeProbe.h'
$runtimeProbeText = Get-Content -LiteralPath $runtimeProbePath -Raw
$executionHostPath = Join-Path $PSScriptRoot '..\Examples\WhisperDesktop\EngineJobExecutionHost.h'
$executionHostText = Get-Content -LiteralPath $executionHostPath -Raw
$adapterPath = Join-Path $PSScriptRoot '..\Examples\WhisperDesktop\EngineJobExecutionServicesAdapter.h'
$adapterText = Get-Content -LiteralPath $adapterPath -Raw
foreach ($requiredText in @('classicCudaEngineRoot', 'ggufCudaEngineRoot')) {
    if ($runtimeProbeText -notmatch [regex]::Escape($requiredText)) {
        throw "The runtime probe is missing external CUDA engine-root support: $requiredText"
    }
}
foreach ($requiredText in @(
    'configuration.classicCudaEngineRoot',
    'configuration.ggufCudaEngineRoot',
    'request.cudaEngineRoot = configuration_.classicCudaEngineRoot',
    'request.cudaEngineRoot = configuration_.ggufCudaEngineRoot'
)) {
    if (($executionHostText + $adapterText) -notmatch [regex]::Escape($requiredText)) {
        throw "The runtime probe/execution adapter is missing selected external CUDA engine routing: $requiredText"
    }
}
$classicHostPath = Join-Path $PSScriptRoot '..\Examples\WhisperDesktop\CudaExecutionHost.h'
$ggufHostPath = Join-Path $PSScriptRoot '..\Examples\WhisperDesktop\TranscribeCudaExecutionHost.h'
foreach ($hostPath in @($classicHostPath, $ggufHostPath)) {
    $hostText = Get-Content -LiteralPath $hostPath -Raw
    if ($hostText -notmatch 'request\.cudaEngineRoot' -or
        $hostText -notmatch 'WindowsEngineBinaryLocator::findInDirectories' -or
        $hostText -notmatch 'CudaRuntimeResolver::scan') {
        throw "CUDA execution host does not resolve and authenticate its external engine/runtime roots: $hostPath"
    }
}

$probePath = Join-Path $PSScriptRoot '..\Examples\WhisperDesktop\CudaDeviceProbe.h'
$probeText = Get-Content -LiteralPath $probePath -Raw
$resolverPath = Join-Path $PSScriptRoot '..\Examples\WhisperDesktop\CudaRuntimeResolver.h'
$resolverText = Get-Content -LiteralPath $resolverPath -Raw
$processRunnerPath = Join-Path $PSScriptRoot '..\Examples\WhisperDesktop\ExternalProcessRunner.h'
$processRunnerText = Get-Content -LiteralPath $processRunnerPath -Raw
$entryPath = Join-Path $PSScriptRoot '..\Examples\WhisperDesktop\WhisperDesktop.cpp'
$entryText = Get-Content -LiteralPath $entryPath -Raw
$classicHostText = Get-Content -LiteralPath $classicHostPath -Raw
$ggufHostText = Get-Content -LiteralPath $ggufHostPath -Raw
$atlTestsPath = Join-Path $PSScriptRoot 'AtlModuleTests\AtlModuleTests.cpp'
$atlTestsText = Get-Content -LiteralPath $atlTestsPath -Raw
foreach ($requiredText in @(
    'ExternalProcess::runHiddenProcessSeparated',
    'CudaRuntimeResolver::probeDriver',
    'runChildMode',
    'parseOutput',
    '30000'
)) {
    if ($probeText -notmatch [regex]::Escape($requiredText)) {
        throw "The isolated CUDA driver probe is missing its bounded child-process protocol: $requiredText"
    }
}
if (($runtimeProbeText + $executionHostText + $classicHostText + $ggufHostText + $dialogText) -match 'CudaRuntimeResolver::probeDriver\s*\(') {
    throw 'The desktop/job preparation path must not call the CUDA Driver API directly; only the isolated probe child may do so.'
}
foreach ($hostText in @($classicHostText, $ggufHostText, $dialogText)) {
    if ($hostText -notmatch 'CudaDeviceProbe::probe') {
        throw 'Each CUDA execution/readiness path must use the isolated driver probe.'
    }
}
foreach ($hostText in @($classicHostText, $ggufHostText)) {
    if ($hostText -notmatch 'closePinnedFiles') {
        throw 'CUDA execution must retain verified runtime file handles until the engine process exits.'
    }
}
foreach ($requiredText in @('sha256FileCached', 'resolvedFileIdentities', 'applyDriverIdentity', 'closePinnedFiles')) {
    if ($resolverText -notmatch [regex]::Escape($requiredText)) {
        throw "The CUDA runtime resolver is missing verified identity/cache protection: $requiredText"
    }
}
if ($processRunnerText -notmatch 'JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE') {
    throw 'The isolated CUDA probe must retain process-job kill-on-close containment.'
}
$childDispatch = $entryText.IndexOf('CudaDeviceProbe::isCommandLineMode', [StringComparison]::Ordinal)
$consoleAttach = $entryText.IndexOf('HeadlessEngineExecutionEvents::attachParentConsole', [StringComparison]::Ordinal)
if ($childDispatch -lt 0 -or $consoleAttach -lt 0 -or $childDispatch -gt $consoleAttach) {
    throw 'The internal CUDA probe must dispatch before the normal headless/WTL startup path.'
}
foreach ($requiredText in @('testCudaDeviceProbeProtocol', 'testVerifiedFileHashCache')) {
    if ($atlTestsText -notmatch [regex]::Escape($requiredText)) {
        throw "The Windows regression suite is missing CUDA probe/cache coverage: $requiredText"
    }
}
$classicBuilderPath = Join-Path $PSScriptRoot '..\scripts\build-whisper-cuda-cli.ps1'
$classicBuilderText = Get-Content -LiteralPath $classicBuilderPath -Raw
foreach ($requiredText in @(
    "`$expectedCommit = '96ec4d9823e9d0211944172da35f9f29134af990'",
    "`$expectedGgmlTree = '95cd75075ba54801c6e80258f78719fa594fd18c'",
    "'--target', 'whisper-cli'",
    "Engine = 'whisper.cpp'",
    "Get-CudaCMakeCacheValue 'GGML_VULKAN'",
    'BuildDirectory = $buildPath',
    'RuntimeRoot = $runtimePath',
    'Get-CudaRuntimeDllInventory -Root $runtimePath',
    "Get-CudaCMakeCacheValue 'CMAKE_CUDA_COMPILER'",
    'CMakeCUDACompiler.cmake',
    'CMAKE_CUDA_COMPILER_VERSION',
    'WriteCudaBackendManifest.ps1'
)) {
    if ($classicBuilderText -notmatch [regex]::Escape($requiredText)) {
        throw "The classic whisper.cpp CUDA builder is missing its authenticated offline build contract: $requiredText"
    }
}
$compilerMetadataFixture = 'set(CMAKE_CUDA_COMPILER_VERSION "12.4.131")'
if ($compilerMetadataFixture -notmatch 'CMAKE_CUDA_COMPILER_VERSION\s+"(?<major>[0-9]+)\.(?<minor>[0-9]+)' -or
    "$($Matches.major).$($Matches.minor)" -cne '12.4') {
    throw 'CMakeCUDACompiler.cmake metadata fixture did not resolve the CUDA 12.4 runtime floor.'
}
if ($classicBuilderText -match 'Invoke-WebRequest|Start-BitsTransfer|git\s+clone|cmake\s+-S') {
    throw 'The classic CUDA builder must not download or configure/fetch external dependencies.'
}
$cudaWorkflowPath = Join-Path $PSScriptRoot '..\.github\workflows\cuda-engine-build.yml'
$cudaWorkflowText = Get-Content -LiteralPath $cudaWorkflowPath -Raw
foreach ($requiredText in @(
    'runs-on: windows-2022',
    'repository: ggml-org/whisper.cpp',
    'repository: handy-computer/transcribe.cpp',
    '96ec4d9823e9d0211944172da35f9f29134af990',
    'fcdf11ce393741db1bf7a84c9d3b6d74c6684866',
    'cuda: ''12.4.1''',
    'toolset: ''14.38''',
    'Microsoft.VisualStudio.Component.VC.14.38.17.8.x86.x64',
    'Microsoft Visual Studio\Installer\setup.exe',
    "CMAKE_PIN: '3.31.6'",
    "NINJA_PIN: '1.13.2'",
    'FETCHCONTENT_FULLY_DISCONNECTED=ON',
    'GGML_VULKAN=OFF',
    'CMAKE_CUDA_ARCHITECTURES=86',
    'GGML_CUDA_COMPRESSION_MODE=none',
    '6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246',
    'ggml-vulkan.dll',
    '-SkipCudaDeviceProbe',
    'WhisperDesktop-classic-whisper-cuda-x64',
    'WhisperDesktop-transcribe-cuda-x64',
    'gpu_execution_tested = $false'
)) {
    if ($cudaWorkflowText -notmatch [regex]::Escape($requiredText)) {
        throw "The hosted CUDA workflow is missing its pinned remote-build contract: $requiredText"
    }
}
if ($cudaWorkflowText -match 'allow-unsupported-compiler|toolset:\s*''14\.44''') {
    throw 'The hosted CUDA workflow must use the documented CUDA-compatible MSVC toolset rather than bypassing NVCC host-compiler validation.'
}
if ($cudaWorkflowText -match 'vs_installer\.exe|--wait') {
    throw 'The hosted runner must invoke setup.exe modify and wait through the process API; --wait is not supported by setup.exe.'
}
if ($cudaWorkflowText -match '(?i)C:\\\\Users\\\\|silero_vad\.onnx.{0,80}(Invoke-WebRequest|curl)|(?:Invoke-WebRequest|curl).{0,80}(silero_vad|\.gguf|\.bin)') {
    throw 'The remote CUDA build workflow must not access user-local paths or download model/VAD assets.'
}
Write-Output 'External CUDA manifest-builder wiring checks passed.'

Write-Output 'CUDA runtime version and bounded PE import tests passed.'
