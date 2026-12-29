param(
    [Parameter(Mandatory = $true)]
    [string]$SourceRoot,
    [Parameter(Mandatory = $true)]
    [string]$OutputRoot,
    [Parameter(Mandatory = $true)]
    [string]$BundlePath,
    [Parameter(Mandatory = $true)]
    [string]$NativeRoot,
    [Parameter(Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string]$RuntimeRoot,
    [switch]$SkipCudaDeviceProbe
)

$ErrorActionPreference = 'Stop'
if ([string]::IsNullOrWhiteSpace($RuntimeRoot) -or -not (Test-Path -LiteralPath $RuntimeRoot -PathType Container)) {
    throw 'RuntimeRoot must identify an existing CUDA runtime folder used to generate the external engine manifest.'
}
Import-Module Microsoft.PowerShell.Utility -Force
Import-Module (Join-Path $PSScriptRoot '..\Tools\CudaRuntimeVersion.psm1') -Force
Import-Module (Join-Path $PSScriptRoot '..\Tools\CudaNativeBundleContract.psm1') -Force

$expectedCommit = 'fcdf11ce393741db1bf7a84c9d3b6d74c6684866'
$expectedGgmlTree = 'ecd3d8ca0a60305f2be05597782071fdac5850eb'
$expectedGgmlUpstream = '2ca32666e16586ff4e8008b8c92f2e534b8e4f51'
$expectedBundleSha256 = '6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246'
$expectedBundleSize = 260549781L

function Invoke-CheckedTool {
    param([string]$FilePath, [string[]]$Arguments, [string]$Description)
    & $FilePath @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Description failed with exit code $LASTEXITCODE." }
}

function Get-PeMachine {
    param([Parameter(Mandatory = $true)][string]$Path)
    $stream = [IO.File]::OpenRead($Path)
    try {
        $reader = [IO.BinaryReader]::new($stream)
        $stream.Position = 0x3c
        $peOffset = $reader.ReadInt32()
        if ($peOffset -lt 0 -or $peOffset -gt ($stream.Length - 26)) { throw "Invalid PE header offset: $Path" }
        $stream.Position = $peOffset
        if ($reader.ReadUInt32() -ne 0x00004550) { throw "Invalid PE signature: $Path" }
        return $reader.ReadUInt16()
    }
    finally { $stream.Dispose() }
}

function Get-ExportNames {
    param([Parameter(Mandatory = $true)][string]$Dumpbin, [Parameter(Mandatory = $true)][string]$DllPath)
    $lines = & $Dumpbin /nologo /exports $DllPath 2>&1
    if ($LASTEXITCODE -ne 0) { throw "dumpbin /exports failed for $DllPath." }
    $names = [Collections.Generic.List[string]]::new()
    foreach ($line in $lines) {
        if ([string]$line -match '^\s*\d+\s+\d+\s+[0-9A-Fa-f]+\s+(\S+)') {
            # dumpbin may append forwarder annotations after the export name.
            # The .def file needs only the actual symbol token.
            $name = $Matches[1].Trim()
            if ($name.StartsWith('transcribe_', [StringComparison]::Ordinal)) { $names.Add($name) }
        }
    }
    $result = @($names | Sort-Object -Unique)
    $requiredExports = @('transcribe_version', 'transcribe_version_commit', 'transcribe_init_backends_default')
    $missingExports = @($requiredExports | Where-Object { $result -notcontains $_ })
    if ($result.Count -lt 20 -or $missingExports.Count -ne 0) {
        throw "transcribe.dll export table is incomplete; found $($result.Count) transcribe_* exports; missing: $($missingExports -join ', ')."
    }
    return $result
}

$SourceRoot = (Resolve-Path -LiteralPath $SourceRoot).Path
$sourceRootItem = Get-Item -LiteralPath $SourceRoot -Force
if (-not $sourceRootItem.PSIsContainer -or ($sourceRootItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
    throw 'The pinned transcribe.cpp source root must be a regular directory, not a reparse point.'
}
if (-not (Test-Path -LiteralPath (Join-Path $SourceRoot 'examples\cli\main.cpp') -PathType Leaf)) { throw "Not a transcribe.cpp source checkout: $SourceRoot" }
$sourceCommit = (& git -C $SourceRoot rev-parse HEAD).Trim().ToLowerInvariant()
if ($LASTEXITCODE -ne 0 -or $sourceCommit -ne $expectedCommit) { throw "Unexpected transcribe.cpp source commit: $sourceCommit" }
$ggmlTree = (& git -C $SourceRoot rev-parse 'HEAD:ggml').Trim().ToLowerInvariant()
if ($LASTEXITCODE -ne 0 -or $ggmlTree -ne $expectedGgmlTree) { throw "Unexpected pinned GGML tree: $ggmlTree" }

$upstreamText = Get-Content -LiteralPath (Join-Path $SourceRoot 'ggml\UPSTREAM') -Raw
if ($upstreamText -notmatch "(?m)^sha:\s+$([regex]::Escape($expectedGgmlUpstream))\s*$") { throw 'GGML upstream commit does not match the pinned build specification.' }
$expectedGgmlPatches = @(
    'patches/ggml/0001-fix-threadpool-oversubscription.patch',
    'patches/ggml/0002-backend-reg-filter.patch',
    'patches/ggml/0003-metal-mapped-buffer-null.patch',
    'patches/ggml/0004-cpu-x86-score-os-xsave-check.patch',
    'patches/ggml/0005-vulkan-keep-physical-devices.patch',
    'patches/ggml/0006-dev-props-device-uuid.patch'
)
$actualGgmlPatches = @($upstreamText -split "`r?`n" | ForEach-Object {
    if ($_ -match '^\s+(patches/.+\.patch)\s*$') { $Matches[1] }
})
if ($actualGgmlPatches.Count -ne $expectedGgmlPatches.Count -or
    [string]::Join("`n", $actualGgmlPatches) -cne [string]::Join("`n", $expectedGgmlPatches)) {
    throw 'GGML downstream patch list/order does not match the pinned build specification.'
}
$cudaWorkflow = Get-Content -LiteralPath (Join-Path $SourceRoot '.github\workflows\cuda-windows.yml') -Raw
if ($cudaWorkflow -notmatch '12\.9\.0') { throw 'Pinned CUDA Windows workflow no longer documents CUDA Toolkit 12.9.0.' }
$cudaPyproject = Get-Content -LiteralPath (Join-Path $SourceRoot 'bindings\python-native-cu12\pyproject.toml') -Raw
if ($cudaPyproject -notmatch 'nvidia-cuda-runtime-cu12>=12\.1' -or $cudaPyproject -notmatch 'nvidia-cublas-cu12>=12\.1') {
    throw 'Pinned CUDA provider no longer declares CUDA runtime/cuBLAS compatibility from 12.1.'
}
if ($cudaPyproject -notmatch 'CMAKE_CUDA_ARCHITECTURES=75;80;86;89;90') { throw 'Pinned CUDA provider architecture list changed; expected SM 8.6 support.' }

if (-not (Test-Path -LiteralPath $BundlePath -PathType Leaf)) { throw "The already-downloaded native bundle is missing: $BundlePath" }
$BundlePath = (Resolve-Path -LiteralPath $BundlePath).Path
$bundleItem = Get-Item -LiteralPath $BundlePath
if (($bundleItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
    throw 'The verified native bundle archive must be a regular file, not a reparse point.'
}
$bundleHash = (Get-FileHash -LiteralPath $BundlePath -Algorithm SHA256).Hash.ToLowerInvariant()
if ($bundleItem.Name -cne 'transcribe-native-0.6.0-windows-x86_64-cuda.tar.gz' -or
    $bundleItem.Length -ne $expectedBundleSize -or $bundleHash -ne $expectedBundleSha256) {
    throw "Official CUDA native bundle identity mismatch (size=$($bundleItem.Length), sha256=$bundleHash)."
}
$NativeRoot = (Resolve-Path -LiteralPath $NativeRoot).Path
if ((Split-Path -Leaf $NativeRoot) -cne 'transcribe-native-windows-x86_64-cuda') {
    throw "NativeRoot must be the existing extracted transcribe-native-windows-x86_64-cuda folder: $NativeRoot"
}
$nativeRootItem = Get-Item -LiteralPath $NativeRoot -Force
if (-not $nativeRootItem.PSIsContainer -or ($nativeRootItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
    throw 'NativeRoot must be an existing regular directory, not a reparse point.'
}
$outputPath = [IO.Path]::GetFullPath($OutputRoot)
if (Test-Path -LiteralPath $outputPath) { throw "Refusing to overwrite existing build-intermediate directory: $outputPath" }
$nativeRootPrefix = $NativeRoot.TrimEnd('\') + '\'
if ($outputPath.Equals($NativeRoot, [StringComparison]::OrdinalIgnoreCase) -or
    $outputPath.StartsWith($nativeRootPrefix, [StringComparison]::OrdinalIgnoreCase)) {
    throw 'OutputRoot must be separate from the existing native bundle directory.'
}
if (-not [IO.Path]::GetPathRoot($outputPath).Equals([IO.Path]::GetPathRoot($NativeRoot), [StringComparison]::OrdinalIgnoreCase)) {
    throw 'OutputRoot and NativeRoot must be on the same volume so new build outputs can be moved without copying.'
}
$nativeCliPath = Join-Path $NativeRoot 'transcribe-cli.exe'
$nativeBuildInfoPath = Join-Path $NativeRoot 'build-info.json'
foreach ($target in @($nativeCliPath, $nativeBuildInfoPath)) {
    if (Test-Path -LiteralPath $target) { throw "Refusing to overwrite an existing native output: $target" }
}
# Never extract over the user's existing bundle. Validate the already-extracted
# files against the pinned archive contents below; a mismatch is a hard failure.
$nativeRoot = $NativeRoot
foreach ($name in @('contract.json', 'transcribe.dll', 'ggml.dll', 'ggml-base.dll', 'ggml-cpu.dll', 'ggml-cuda.dll')) {
    $nativePath = Join-Path $nativeRoot $name
    if (-not (Test-Path -LiteralPath $nativePath -PathType Leaf)) { throw "Native bundle is missing $name." }
    if (((Get-Item -LiteralPath $nativePath -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw "Native bundle file must not be a reparse point: $name"
    }
}
$expectedNativeDllHashes = @{
    'transcribe.dll' = 'd9234957f00818c099453f0eb900de385fd12a236349ec602755703cbc82c50a'
    'ggml.dll' = '83dd7e54f74daba793064e72e16773006fc6cdd06cdf65b722e92b5eac4b5583'
    'ggml-base.dll' = 'd8f06a0a82bd0f899d42876c54aca52e1d794bb22bea2850e9d571c275313889'
    'ggml-cpu.dll' = 'a0fabf134cb7d755534ae552f8cebd113c0f7a2947d8e5721e43db0b74eea09f'
    'ggml-cuda.dll' = 'e2ec487def48f15f1993c8a562efdf588455f7f66a118538859949b5e0ef866b'
}
foreach ($name in $expectedNativeDllHashes.Keys) {
    $actualHash = (Get-FileHash -LiteralPath (Join-Path $nativeRoot $name) -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actualHash -cne $expectedNativeDllHashes[$name]) { throw "Extracted native DLL differs from the pinned v0.6.0 archive content: $name" }
}
Assert-CudaNativeBundleDllSet -Root $nativeRoot -ExpectedDllNames @('transcribe.dll', 'ggml.dll', 'ggml-base.dll', 'ggml-cpu.dll', 'ggml-cuda.dll')
$unexpectedBackendDlls = @(Get-ChildItem -LiteralPath $nativeRoot -Filter 'ggml-*.dll' -File | Where-Object {
    $_.Name -notin @('ggml-base.dll', 'ggml-cpu.dll', 'ggml-cuda.dll')
})
if ($unexpectedBackendDlls.Count -ne 0) {
    throw "The selected native folder contains an unapproved backend plugin: $($unexpectedBackendDlls.Name -join ', ')"
}

$contract = Get-Content -LiteralPath (Join-Path $nativeRoot 'contract.json') -Raw | ConvertFrom-Json
if ($contract.version -ne '0.6.0' -or $contract.header_hash -ne 'bbf5386cbd965136' -or
    $null -ne $contract.lane -or [string]::Join(',', @($contract.backends)) -cne 'cuda,vulkan,cpu') {
    throw 'Native bundle contract does not match transcribe.cpp v0.6.0 CUDA.'
}

$module = [IO.Path]::Combine($nativeRoot, 'transcribe.dll')
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class TranscribeBuildProbe {
  [DllImport("kernel32.dll", SetLastError=true, CharSet=CharSet.Unicode)] public static extern bool SetDllDirectoryW(string path);
  [DllImport("kernel32.dll", SetLastError=true, CharSet=CharSet.Unicode)] public static extern IntPtr LoadLibraryW(string path);
  [DllImport("kernel32.dll", SetLastError=true, CharSet=CharSet.Ansi, ExactSpelling=true)] public static extern IntPtr GetProcAddress(IntPtr module, string name);
  [DllImport("kernel32.dll", SetLastError=true)] public static extern bool FreeLibrary(IntPtr module);
  [UnmanagedFunctionPointer(CallingConvention.Cdecl)] public delegate IntPtr GetString();
  [UnmanagedFunctionPointer(CallingConvention.Cdecl)] public delegate int InitBackends();
  [UnmanagedFunctionPointer(CallingConvention.Cdecl)] public delegate int DeviceCount();
}
'@
$oldPath = $env:PATH
$runtimeDirectories = @()
if (-not [string]::IsNullOrWhiteSpace($RuntimeRoot)) {
    if (-not (Test-Path -LiteralPath $RuntimeRoot -PathType Container)) { throw "Existing CUDA runtime directory not found: $RuntimeRoot" }
    if (((Get-Item -LiteralPath $RuntimeRoot -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw 'RuntimeRoot must be a regular directory, not a reparse point.'
    }
    $runtimeDlls = @{}
    $runtimeInventory = @(Get-CudaRuntimeDllInventory -Root $RuntimeRoot)
    foreach ($name in @('cudart64_12.dll','cublas64_12.dll','cublasLt64_12.dll')) {
        $matches = @($runtimeInventory | Where-Object { $_.Name -ieq $name })
        if ($matches.Count -ne 1) { throw "Expected exactly one existing $name under RuntimeRoot; found $($matches.Count)." }
        if (($matches[0].Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw "CUDA runtime DLL must not be a reparse point: $($matches[0].FullName)"
        }
        $version = Get-CudaRuntimeVersionFromFile -Path $matches[0].FullName
        if (-not (Test-CudaRuntimeVersionAtLeast -Actual $version -Required ([Version]'12.4'))) {
            throw "Existing $name runtime $version is below the application minimum 12.4."
        }
        $runtimeDlls[$name] = $matches[0].FullName
        $runtimeDirectories += $matches[0].DirectoryName
    }
}
$runtimeDirectories = @($runtimeDirectories | Sort-Object -Unique)
$loaded = [IntPtr]::Zero
try {
    $env:PATH = (@($nativeRoot) + $runtimeDirectories + @($oldPath)) -join ';'
    [void][TranscribeBuildProbe]::SetDllDirectoryW($nativeRoot)
    $loaded = [TranscribeBuildProbe]::LoadLibraryW($module)
    if ($loaded -eq [IntPtr]::Zero) { throw "Could not load transcribe.dll: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())" }
try {
    foreach ($entry in @(@('transcribe_version', [TranscribeBuildProbe+GetString]), @('transcribe_version_commit', [TranscribeBuildProbe+GetString]))) {
        $proc = [TranscribeBuildProbe]::GetProcAddress($loaded, $entry[0])
        if ($proc -eq [IntPtr]::Zero) { throw "Missing required export $($entry[0])." }
        $delegate = [Runtime.InteropServices.Marshal]::GetDelegateForFunctionPointer($proc, $entry[1])
        $value = [Runtime.InteropServices.Marshal]::PtrToStringAnsi($delegate.Invoke())
        if ($entry[0] -eq 'transcribe_version' -and $value -ne '0.6.0') { throw "Native DLL reports unexpected version: $value" }
        if ($entry[0] -eq 'transcribe_version_commit' -and -not $expectedCommit.StartsWith($value, [StringComparison]::OrdinalIgnoreCase)) { throw "Native DLL reports unexpected source commit: $value" }
    }
    if (-not [string]::IsNullOrWhiteSpace($RuntimeRoot) -and -not $SkipCudaDeviceProbe) {
        $initProc = [TranscribeBuildProbe]::GetProcAddress($loaded, 'transcribe_init_backends_default')
        $countProc = [TranscribeBuildProbe]::GetProcAddress($loaded, 'transcribe_device_count')
        if ($initProc -eq [IntPtr]::Zero -or $countProc -eq [IntPtr]::Zero) { throw 'Native DLL is missing CUDA backend initialization/device-count exports.' }
        $init = [Runtime.InteropServices.Marshal]::GetDelegateForFunctionPointer($initProc, [TranscribeBuildProbe+InitBackends])
        $count = [Runtime.InteropServices.Marshal]::GetDelegateForFunctionPointer($countProc, [TranscribeBuildProbe+DeviceCount])
        $initResult = $init.Invoke()
        if ($initResult -ne 0) { throw "transcribe_init_backends_default failed: $initResult" }
        $deviceCount = $count.Invoke()
        if ($deviceCount -lt 2) { throw "Expected CPU plus at least one CUDA device; transcribe_device_count returned $deviceCount." }
        Write-Host "Local CUDA runtime initialization succeeded; transcribe_device_count=$deviceCount."
    }
    elseif ($SkipCudaDeviceProbe) {
        Write-Host 'CUDA device initialization was intentionally skipped: this build runner has no guaranteed NVIDIA GPU. Static PE imports, DLL identity, runtime closure, and CLI linkage are still validated.'
    }
}
finally { if ($loaded -ne [IntPtr]::Zero) { [void][TranscribeBuildProbe]::FreeLibrary($loaded) } }
}
finally {
    [void][TranscribeBuildProbe]::SetDllDirectoryW($null)
    $env:PATH = $oldPath
}

$cudaModule = Join-Path $nativeRoot 'ggml-cuda.dll'
$imports = @(Get-CudaPeImports -Path $cudaModule | ForEach-Object { $_.Name.ToLowerInvariant() })
foreach ($required in @('cudart64_12.dll', 'cublas64_12.dll', 'cublaslt64_12.dll', 'nvcuda.dll', 'ggml-base.dll')) {
    if ($imports -notcontains $required) { throw "CUDA plugin import closure is missing $required." }
}
$transcribeImports = @(Get-CudaPeImports -Path (Join-Path $nativeRoot 'transcribe.dll') | ForEach-Object { $_.Name.ToLowerInvariant() })
foreach ($required in @('ggml.dll', 'ggml-base.dll')) {
    if ($transcribeImports -notcontains $required) { throw "transcribe.dll import closure is missing $required." }
}
foreach ($name in @('ggml.dll', 'ggml-cpu.dll')) {
    $companionImports = @(Get-CudaPeImports -Path (Join-Path $nativeRoot $name) | ForEach-Object { $_.Name.ToLowerInvariant() })
    if ($companionImports -notcontains 'ggml-base.dll') { throw "$name import closure is missing ggml-base.dll." }
}
foreach ($name in @('transcribe.dll', 'ggml.dll', 'ggml-base.dll', 'ggml-cpu.dll', 'ggml-cuda.dll')) {
    $path = Join-Path $nativeRoot $name
    if ((Get-PeMachine -Path $path) -ne 0x8664) { throw "Native component is not x64: $name" }
}

$dumpbin = (Get-Command dumpbin.exe -ErrorAction Stop).Source
$libExe = (Get-Command lib.exe -ErrorAction Stop).Source
$clExe = (Get-Command cl.exe -ErrorAction Stop).Source
$linkExe = (Get-Command link.exe -ErrorAction Stop).Source
$exports = @(Get-ExportNames -Dumpbin $dumpbin -DllPath (Join-Path $nativeRoot 'transcribe.dll'))
New-Item -ItemType Directory -Path $outputPath | Out-Null
$OutputRoot = $outputPath
$defPath = Join-Path $OutputRoot 'transcribe.def'
@('LIBRARY transcribe.dll', 'EXPORTS') + $exports | Set-Content -LiteralPath $defPath -Encoding ascii
$importLib = Join-Path $OutputRoot 'transcribe.lib'
Invoke-CheckedTool -FilePath $libExe -Arguments @('/nologo', "/def:$defPath", '/machine:x64', "/out:$importLib") -Description 'Generate transcribe.dll import library'

$objectRoot = Join-Path $OutputRoot 'obj'
New-Item -ItemType Directory -Path $objectRoot | Out-Null
$includeArgs = @(
    "/I$(Join-Path $SourceRoot 'include')",
    "/I$(Join-Path $SourceRoot 'ggml\include')",
    "/I$(Join-Path $SourceRoot 'examples\cli')",
    "/I$(Join-Path $SourceRoot 'examples\common')"
)
$sources = @(
    (Join-Path $SourceRoot 'examples\cli\main.cpp'),
    (Join-Path $SourceRoot 'examples\cli\asr.cpp'),
    (Join-Path $SourceRoot 'examples\cli\diarize.cpp'),
    (Join-Path $SourceRoot 'examples\cli\langid.cpp'),
    (Join-Path $SourceRoot 'examples\cli\vad.cpp'),
    (Join-Path $SourceRoot 'examples\cli\turn.cpp'),
    (Join-Path $SourceRoot 'examples\common\wav.cpp')
)
$compileArgs = @('/nologo', '/std:c++17', '/EHsc', '/O2', '/MD', '/W3', '/permissive-', '/Zc:__cplusplus', '/utf-8', '/D_CRT_SECURE_NO_WARNINGS') + $includeArgs + @("/Fo$objectRoot\", '/c') + $sources
Invoke-CheckedTool -FilePath $clExe -Arguments $compileArgs -Description 'Compile pinned transcribe.cpp CLI sources'
$objects = @(Get-ChildItem -LiteralPath $objectRoot -Filter '*.obj' -File | Sort-Object Name | ForEach-Object { $_.FullName })
if ($objects.Count -ne $sources.Count) { throw "Expected $($sources.Count) CLI object files, found $($objects.Count)." }
$cliPath = Join-Path $OutputRoot 'transcribe-cli.exe'
if (Test-Path -LiteralPath $cliPath) { throw "Refusing to overwrite an existing CLI build output: $cliPath" }
$linkArgs = @('/nologo', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO', '/OPT:REF', '/OPT:ICF', "/OUT:$cliPath") + $objects + @($importLib)
Invoke-CheckedTool -FilePath $linkExe -Arguments $linkArgs -Description 'Link pinned transcribe.cpp CLI'
if ((Get-PeMachine -Path $cliPath) -ne 0x8664) { throw 'Built transcribe-cli.exe is not x64.' }
$cliImports = @(Get-CudaPeImports -Path $cliPath | ForEach-Object { $_.Name.ToLowerInvariant() })
if ($cliImports -notcontains 'transcribe.dll') { throw 'Built CLI does not import the exact transcribe.dll runtime.' }

$smokeRoot = Join-Path $OutputRoot 'cli-smoke'
New-Item -ItemType Directory -Path $smokeRoot | Out-Null
Copy-Item -LiteralPath $cliPath -Destination (Join-Path $smokeRoot 'transcribe-cli.exe')
foreach ($name in @('transcribe.dll', 'ggml.dll', 'ggml-base.dll', 'ggml-cpu.dll')) {
    Copy-Item -LiteralPath (Join-Path $nativeRoot $name) -Destination (Join-Path $smokeRoot $name)
}
$oldPath = $env:PATH
try {
    $env:PATH = "$smokeRoot;$oldPath"
    $helpOutput = @(& (Join-Path $smokeRoot 'transcribe-cli.exe') --help 2>&1)
    if ($LASTEXITCODE -ne 0) { throw "transcribe-cli --help failed with exit code $LASTEXITCODE." }
    $helpText = $helpOutput -join "`n"
    foreach ($option in @('--backend', '--device', '--batch-jsonl')) {
        if ($helpText -notmatch [regex]::Escape($option)) { throw "Built CLI help is missing required option $option." }
    }
}
finally { $env:PATH = $oldPath }

$forbiddenFiles = @(Get-ChildItem -LiteralPath $nativeRoot -Recurse -File | Where-Object {
    $_.Name -match '^(cudart|cublas|cublaslt|nvrtc|nvcuda).*\.dll$' -or
    $_.Extension -in @('.gguf', '.bin') -or $_.Name -ieq 'silero_vad.onnx'
})
if ($forbiddenFiles.Count -ne 0) { throw "Output unexpectedly contains prohibited runtime/model files: $($forbiddenFiles.FullName -join ', ')" }

$clVersion = (Get-Item -LiteralPath $clExe -Force).VersionInfo.FileVersion
if ($clVersion -notmatch '^19\.38\.') { throw "The transcribe.cpp CUDA CLI requires the CUDA-supported MSVC 14.38 compiler; found $clVersion at $clExe." }
$dllHashes = [ordered]@{}
foreach ($name in @('transcribe.dll', 'ggml.dll', 'ggml-base.dll', 'ggml-cpu.dll', 'ggml-cuda.dll', 'transcribe-cli.exe')) {
    $hashPath = if ($name -ceq 'transcribe-cli.exe') { $cliPath } else { Join-Path $nativeRoot $name }
    $dllHashes[$name] = (Get-FileHash -LiteralPath $hashPath -Algorithm SHA256).Hash.ToLowerInvariant()
}
$buildInfo = [ordered]@{
    engine = 'transcribe.cpp'
    version = '0.6.0'
    source_commit = $sourceCommit
    ggml_tree = $ggmlTree
    ggml_upstream_commit = $expectedGgmlUpstream
    ggml_patch_count = 6
    official_native_bundle = 'transcribe-native-0.6.0-windows-x86_64-cuda.tar.gz'
    official_native_bundle_sha256 = $bundleHash
    official_native_bundle_size = $expectedBundleSize
    bundle_asset = 'windows-x86_64-cuda'
    official_contract = $contract
    official_cuda_build_toolkit = '12.9.0'
    declared_cuda_runtime_minimum = '12.1'
    cuda_architectures = @(75, 80, 86, 89, 90)
    staged_backends = @('cpu', 'cuda')
    cli_compiler = $clVersion
    cli_source_files = @('examples/cli/main.cpp', 'examples/cli/asr.cpp', 'examples/cli/diarize.cpp', 'examples/cli/langid.cpp', 'examples/cli/vad.cpp', 'examples/cli/turn.cpp', 'examples/common/wav.cpp')
    dll_sha256 = $dllHashes
    cuda_runtime_dlls_bundled = $false
    model_weights_bundled = $false
    silero_vad_model_bundled = $false
}
$buildInfoPath = Join-Path $OutputRoot 'build-info.json'
$buildInfoJson = $buildInfo | ConvertTo-Json -Depth 12
$buildInfoStream = [IO.File]::Open($buildInfoPath, [IO.FileMode]::CreateNew, [IO.FileAccess]::Write, [IO.FileShare]::None)
try {
    $buildInfoWriter = [IO.StreamWriter]::new($buildInfoStream, [Text.UTF8Encoding]::new($true))
    try { $buildInfoWriter.WriteLine($buildInfoJson) }
    finally { $buildInfoWriter.Dispose() }
}
finally { if ($buildInfoStream) { $buildInfoStream.Dispose() } }
$buildInfoHash = (Get-FileHash -LiteralPath $buildInfoPath -Algorithm SHA256).Hash.ToLowerInvariant()

# Publish only the two newly generated outputs, with create-new semantics. The
# pre-existing archive and DLLs are never extracted, copied, moved or replaced.
$nativeManifestPath = Join-Path $NativeRoot 'cuda-backend.manifest'
if ((Test-Path -LiteralPath $nativeCliPath) -or
    (Test-Path -LiteralPath $nativeBuildInfoPath) -or
    (Test-Path -LiteralPath $nativeManifestPath)) {
    throw 'A native CLI, build-info or CUDA manifest destination already exists; refusing to overwrite it.'
}
$nativeCliPublished = $false
$nativeBuildInfoPublished = $false
[IO.File]::Move($cliPath, $nativeCliPath)
$nativeCliPublished = $true
try {
    [IO.File]::Move($buildInfoPath, $nativeBuildInfoPath)
    $nativeBuildInfoPublished = $true
}
catch {
    $publishError = $_.Exception.Message
    try {
        if ($nativeCliPublished -and (Test-Path -LiteralPath $nativeCliPath -PathType Leaf) -and
            (Get-FileHash -LiteralPath $nativeCliPath -Algorithm SHA256).Hash.ToLowerInvariant() -ceq $dllHashes['transcribe-cli.exe']) {
            [IO.File]::Delete($nativeCliPath)
        }
    }
    catch {
        throw "Could not publish build-info.json ($publishError); rollback of the newly created CLI also failed: $($_.Exception.Message)"
    }
    throw "Could not publish build-info.json; the newly created CLI output was rolled back: $publishError"
}


# The external engine folder is not ready until the executable, pinned native
# companions, and exact CUDA runtime dependency closure are authenticated.
# This uses the existing official archive/build-info and selected runtime folder;
# it performs no download, archive extraction, or replacement of existing files.
try {
    $manifestArguments = @{
        Engine = 'transcribe.cpp'
        SourceRoot = $SourceRoot
        PrebuiltBuildInfo = $nativeBuildInfoPath
        PrebuiltBundle = $BundlePath
        CudaArchitectures = '75;80;86;89;90'
        Executable = $nativeCliPath
        RuntimeRoot = $RuntimeRoot
        MinimumRuntimeVersion = '12.4'
        RuntimeDlls = @('cudart64_12.dll', 'cublas64_12.dll', 'cublasLt64_12.dll')
    }
    & (Join-Path $PSScriptRoot '..\Tools\WriteCudaBackendManifest.ps1') @manifestArguments
    if (-not (Test-Path -LiteralPath $nativeManifestPath -PathType Leaf)) {
        throw 'CUDA backend manifest writer returned without creating the expected sidecar.'
    }
}
catch {
    $manifestError = $_.Exception.Message
    try {
        if ($nativeBuildInfoPublished -and (Test-Path -LiteralPath $nativeBuildInfoPath -PathType Leaf) -and
            (Get-FileHash -LiteralPath $nativeBuildInfoPath -Algorithm SHA256).Hash.ToLowerInvariant() -ceq $buildInfoHash) {
            [IO.File]::Delete($nativeBuildInfoPath)
        }
        if ($nativeCliPublished -and (Test-Path -LiteralPath $nativeCliPath -PathType Leaf) -and
            (Get-FileHash -LiteralPath $nativeCliPath -Algorithm SHA256).Hash.ToLowerInvariant() -ceq $dllHashes['transcribe-cli.exe']) {
            [IO.File]::Delete($nativeCliPath)
        }
    }
    catch {
        throw "CUDA manifest generation failed ($manifestError); rollback also failed: $($_.Exception.Message)"
    }
    throw "CUDA manifest generation failed; the newly published CLI/build-info were rolled back: $manifestError"
}

Write-Host "Built exact-source transcribe.cpp CUDA CLI: $nativeCliPath"
Write-Host "Source=$sourceCommit GGML=$ggmlTree bundle=$bundleHash"
Write-Host "CLI SHA256=$($dllHashes['transcribe-cli.exe'])"
Write-Host 'Used only the supplied local archive and existing extracted DLLs; no network access or archive re-extraction occurred.'
Write-Host 'No CUDA Toolkit/runtime DLLs, model weights, or Silero VAD model were downloaded or bundled.'
