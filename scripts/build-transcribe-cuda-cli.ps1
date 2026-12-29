param(
    [Parameter(Mandatory = $true)]
    [string]$SourceRoot,
    [Parameter(Mandatory = $true)]
    [string]$OutputRoot
)

$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot '..\Tools\CudaRuntimeVersion.psm1') -Force
if ($PSVersionTable.PSVersion.Major -lt 6) { [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12 }

$expectedCommit = 'fcdf11ce393741db1bf7a84c9d3b6d74c6684866'
$expectedGgmlTree = 'ecd3d8ca0a60305f2be05597782071fdac5850eb'
$expectedGgmlUpstream = '2ca32666e16586ff4e8008b8c92f2e534b8e4f51'
$expectedBundleSha256 = '6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246'
$expectedBundleSize = 260549781L
$bundleUrl = 'https://github.com/handy-computer/transcribe.cpp/releases/download/v0.6.0/transcribe-native-0.6.0-windows-x86_64-cuda.tar.gz'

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
        if ([string]$line -match '^\s*\d+\s+\d+\s+[0-9A-Fa-f]+\s+(.+?)\s*$') {
            $name = $Matches[1].Trim()
            if ($name.StartsWith('transcribe_', [StringComparison]::Ordinal)) { $names.Add($name) }
        }
    }
    $result = @($names | Sort-Object -Unique)
    if ($result.Count -lt 20 -or $result -notcontains 'transcribe_version' -or $result -notcontains 'transcribe_version_commit' -or $result -notcontains 'transcribe_init_backends_default') {
        throw "transcribe.dll export table is incomplete; found $($result.Count) transcribe_* exports."
    }
    return $result
}

$SourceRoot = (Resolve-Path -LiteralPath $SourceRoot).Path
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

if (Test-Path -LiteralPath $OutputRoot) { throw "Refusing to overwrite existing output directory: $OutputRoot" }
New-Item -ItemType Directory -Path $OutputRoot | Out-Null
$bundlePath = Join-Path $env:RUNNER_TEMP 'transcribe-native-0.6.0-windows-x86_64-cuda.tar.gz'
Invoke-WebRequest -Uri $bundleUrl -OutFile $bundlePath
$bundleItem = Get-Item -LiteralPath $bundlePath
$bundleHash = (Get-FileHash -LiteralPath $bundlePath -Algorithm SHA256).Hash.ToLowerInvariant()
if ($bundleItem.Length -ne $expectedBundleSize -or $bundleHash -ne $expectedBundleSha256) {
    throw "Official CUDA native bundle identity mismatch (size=$($bundleItem.Length), sha256=$bundleHash)."
}

$bundleRoot = Join-Path $OutputRoot 'transcribe-cuda-cli-v0.6.0-win-x64'
New-Item -ItemType Directory -Path $bundleRoot | Out-Null
$members = @(
    'transcribe-native-windows-x86_64-cuda/contract.json',
    'transcribe-native-windows-x86_64-cuda/transcribe.dll',
    'transcribe-native-windows-x86_64-cuda/ggml.dll',
    'transcribe-native-windows-x86_64-cuda/ggml-base.dll',
    'transcribe-native-windows-x86_64-cuda/ggml-cpu.dll',
    'transcribe-native-windows-x86_64-cuda/ggml-cuda.dll',
    'transcribe-native-windows-x86_64-cuda/licenses/LICENSE',
    'transcribe-native-windows-x86_64-cuda/licenses/LICENSE-ggml',
    'transcribe-native-windows-x86_64-cuda/licenses/LICENSE-miniz',
    'transcribe-native-windows-x86_64-cuda/licenses/LICENSE-silero_vad'
)
Invoke-CheckedTool -FilePath 'tar.exe' -Arguments (@('-xzf', $bundlePath, '-C', $OutputRoot) + $members) -Description 'Extract official native CUDA bundle'
$nativeRoot = Join-Path $OutputRoot 'transcribe-native-windows-x86_64-cuda'
foreach ($name in @('contract.json', 'transcribe.dll', 'ggml.dll', 'ggml-base.dll', 'ggml-cpu.dll', 'ggml-cuda.dll')) {
    if (-not (Test-Path -LiteralPath (Join-Path $nativeRoot $name) -PathType Leaf)) { throw "Native bundle is missing $name." }
}

$contract = Get-Content -LiteralPath (Join-Path $nativeRoot 'contract.json') -Raw | ConvertFrom-Json
if ($contract.version -ne '0.6.0' -or $contract.header_hash -ne 'bbf5386cbd965136' -or $contract.backends -notcontains 'cuda') {
    throw 'Native bundle contract does not match transcribe.cpp v0.6.0 CUDA.'
}

$module = [IO.Path]::Combine($nativeRoot, 'transcribe.dll')
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class TranscribeBuildProbe {
  [DllImport("kernel32.dll", SetLastError=true, CharSet=CharSet.Unicode)] public static extern IntPtr LoadLibraryW(string path);
  [DllImport("kernel32.dll", SetLastError=true, CharSet=CharSet.Ansi, ExactSpelling=true)] public static extern IntPtr GetProcAddress(IntPtr module, string name);
  [DllImport("kernel32.dll", SetLastError=true)] public static extern bool FreeLibrary(IntPtr module);
  [UnmanagedFunctionPointer(CallingConvention.Cdecl)] public delegate IntPtr GetString();
}
'@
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
}
finally { [void][TranscribeBuildProbe]::FreeLibrary($loaded) }

$cudaModule = Join-Path $nativeRoot 'ggml-cuda.dll'
$imports = @(Get-CudaPeImports -Path $cudaModule | ForEach-Object { $_.DllName.ToLowerInvariant() })
foreach ($required in @('cudart64_12.dll', 'cublas64_12.dll', 'cublaslt64_12.dll', 'nvcuda.dll', 'ggml-base.dll')) {
    if ($imports -notcontains $required) { throw "CUDA plugin import closure is missing $required." }
}
$transcribeImports = @(Get-CudaPeImports -Path (Join-Path $nativeRoot 'transcribe.dll') | ForEach-Object { $_.DllName.ToLowerInvariant() })
foreach ($required in @('ggml.dll', 'ggml-base.dll')) {
    if ($transcribeImports -notcontains $required) { throw "transcribe.dll import closure is missing $required." }
}
foreach ($name in @('ggml.dll', 'ggml-cpu.dll')) {
    $companionImports = @(Get-CudaPeImports -Path (Join-Path $nativeRoot $name) | ForEach-Object { $_.DllName.ToLowerInvariant() })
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
$cliPath = Join-Path $nativeRoot 'transcribe-cli.exe'
$linkArgs = @('/nologo', '/MACHINE:X64', '/SUBSYSTEM:CONSOLE', '/INCREMENTAL:NO', '/OPT:REF', '/OPT:ICF', "/OUT:$cliPath") + $objects + @($importLib)
Invoke-CheckedTool -FilePath $linkExe -Arguments $linkArgs -Description 'Link pinned transcribe.cpp CLI'
if ((Get-PeMachine -Path $cliPath) -ne 0x8664) { throw 'Built transcribe-cli.exe is not x64.' }
$cliImports = @(Get-CudaPeImports -Path $cliPath | ForEach-Object { $_.DllName.ToLowerInvariant() })
if ($cliImports -notcontains 'transcribe.dll') { throw 'Built CLI does not import the exact transcribe.dll runtime.' }

$smokeRoot = Join-Path $OutputRoot 'cli-smoke'
New-Item -ItemType Directory -Path $smokeRoot | Out-Null
foreach ($name in @('transcribe-cli.exe', 'transcribe.dll', 'ggml.dll', 'ggml-base.dll', 'ggml-cpu.dll')) {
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

$clVersion = (& $clExe /Bv 2>&1 | Select-String -Pattern 'Compiler Version' | Select-Object -First 1).Line
$dllHashes = [ordered]@{}
foreach ($name in @('transcribe.dll', 'ggml.dll', 'ggml-base.dll', 'ggml-cpu.dll', 'ggml-cuda.dll', 'transcribe-cli.exe')) {
    $dllHashes[$name] = (Get-FileHash -LiteralPath (Join-Path $nativeRoot $name) -Algorithm SHA256).Hash.ToLowerInvariant()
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
$buildInfoPath = Join-Path $nativeRoot 'build-info.json'
$buildInfo | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $buildInfoPath -Encoding utf8

$zipPath = Join-Path $OutputRoot 'transcribe-cuda-cli-v0.6.0-win-x64.zip'
Compress-Archive -Path (Join-Path $nativeRoot '*') -DestinationPath $zipPath -CompressionLevel Optimal
$zipHash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
Write-Host "Built exact-source transcribe.cpp CUDA CLI: $cliPath"
Write-Host "Source=$sourceCommit GGML=$ggmlTree bundle=$bundleHash"
Write-Host "CLI SHA256=$($dllHashes['transcribe-cli.exe']) ZIP SHA256=$zipHash"
Write-Host 'No CUDA Toolkit/runtime DLLs, model weights, or Silero VAD model were downloaded or bundled.'
