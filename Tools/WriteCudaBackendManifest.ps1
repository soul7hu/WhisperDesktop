[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)]
    [ValidateSet('whisper.cpp','transcribe.cpp')]
    [string] $Engine,

    [Parameter(Mandatory=$true)]
    [string] $SourceRoot,

    [Parameter(Mandatory=$true)]
    [string] $BuildDirectory,

    [Parameter(Mandatory=$true)]
    [string] $CudaArchitectures,

    [Parameter(Mandatory=$true)]
    [string] $Executable,

    [Parameter(Mandatory=$true)]
    [string] $RuntimeRoot,

    [string] $OutputPath,

    [Parameter(Mandatory=$true)]
    [string] $MinimumRuntimeVersion,

    [string] $Plugin,

    [Parameter(Mandatory=$true)]
    [ValidateNotNullOrEmpty()]
    [string[]] $RuntimeDlls,

    [string[]] $DynamicDlls = @()
)

# MinimumRuntimeVersion is build provenance: pass the CUDA major.minor used to
# compile this executable. Do not copy the version from the machine that happens
# to package it; the resolver uses this value to reject older runtime DLLs.

$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot 'CudaRuntimeVersion.psm1') -Force

if (-not (Test-Path -LiteralPath $Executable -PathType Leaf)) {
    throw "CUDA executable not found: $Executable"
}
if (-not (Test-Path -LiteralPath $RuntimeRoot -PathType Container)) {
    throw "Existing CUDA runtime folder not found: $RuntimeRoot"
}
$runtimeRootPath = (Resolve-Path -LiteralPath $RuntimeRoot).Path
if (((Get-Item -LiteralPath $runtimeRootPath).Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
    throw 'The selected CUDA runtime root must not be a reparse point.'
}
if ($MinimumRuntimeVersion -notmatch '^(?<major>[0-9]+)\.(?<minor>[0-9]+)$') {
    throw 'MinimumRuntimeVersion must be a major.minor value recorded from the CUDA build toolchain (for example 12.4).'
}
$minimumMajor = [int]$Matches.major
$minimumMinor = [int]$Matches.minor
if ($minimumMajor -lt 12 -or ($minimumMajor -eq 12 -and $minimumMinor -lt 4)) {
    throw 'CUDA 12.4 or newer is required by the supported Windows runtime contract.'
}
$MinimumRuntimeVersion = "$minimumMajor.$minimumMinor"

switch ($Engine) {
    'whisper.cpp' {
        $engineCommit = '96ec4d9823e9d0211944172da35f9f29134af990'
        $ggmlIdentity = 'tree:95cd75075ba54801c6e80258f78719fa594fd18c'
    }
    'transcribe.cpp' {
        $engineCommit = 'fcdf11ce393741db1bf7a84c9d3b6d74c6684866'
        $ggmlIdentity = 'tree:ecd3d8ca0a60305f2be05597782071fdac5850eb'
    }
}

$executable = (Resolve-Path -LiteralPath $Executable).Path
$executableHash = (Get-FileHash -LiteralPath $executable -Algorithm SHA256).Hash.ToLowerInvariant()
$applicationDirectory = Split-Path -Parent $executable
$manifestPath = if ([string]::IsNullOrWhiteSpace($OutputPath)) {
    Join-Path $applicationDirectory 'cuda-backend.manifest'
} else {
    [IO.Path]::GetFullPath($OutputPath)
}
if ([IO.Path]::GetFileName($manifestPath) -cne 'cuda-backend.manifest') {
    throw 'OutputPath must name cuda-backend.manifest.'
}
$sourceRootPath = (Resolve-Path -LiteralPath $SourceRoot).Path.TrimEnd('\')
$buildDirectoryPath = (Resolve-Path -LiteralPath $BuildDirectory).Path.TrimEnd('\')
if (-not (Test-Path -LiteralPath (Join-Path $buildDirectoryPath 'CMakeCache.txt') -PathType Leaf)) {
    throw "CMakeCache.txt was not found in the declared CUDA build directory: $buildDirectoryPath"
}
if (-not $executable.StartsWith($buildDirectoryPath + '\', [StringComparison]::OrdinalIgnoreCase)) {
    throw 'The executable must be the exact build output inside the declared CMake build directory.'
}
$cmakeCache = Get-Content -LiteralPath (Join-Path $buildDirectoryPath 'CMakeCache.txt') -Raw
function Get-CMakeCacheValue([string]$Name, [string]$Cache) {
    $match = [regex]::Match($Cache, "(?m)^$([regex]::Escape($Name)):[^=]*=(.*)$")
    if (-not $match.Success) { return $null }
    return $match.Groups[1].Value.Trim()
}
$cmakeHome = Get-CMakeCacheValue 'CMAKE_HOME_DIRECTORY' $cmakeCache
if (-not $cmakeHome -or -not ([IO.Path]::GetFullPath($cmakeHome).TrimEnd('\')).Equals($sourceRootPath, [StringComparison]::OrdinalIgnoreCase)) {
    throw 'CMake source directory does not match the declared pinned source checkout.'
}
$cmakeCudaVersion = Get-CMakeCacheValue 'CMAKE_CUDA_COMPILER_VERSION' $cmakeCache
if (-not $cmakeCudaVersion) { $cmakeCudaVersion = Get-CMakeCacheValue 'CUDAToolkit_VERSION' $cmakeCache }
if (-not $cmakeCudaVersion) {
    $cudaCompiler = Get-CMakeCacheValue 'CMAKE_CUDA_COMPILER' $cmakeCache
    if ($cudaCompiler) {
        if (-not [IO.Path]::IsPathRooted($cudaCompiler)) { $cudaCompiler = Join-Path $buildDirectoryPath $cudaCompiler }
        if (Test-Path -LiteralPath $cudaCompiler -PathType Leaf) {
            $compilerOutput = (& $cudaCompiler --version 2>&1 | Out-String)
            if ($compilerOutput -match 'release\s+(?<major>[0-9]+)\.(?<minor>[0-9]+)') {
                $cmakeCudaVersion = "$($Matches.major).$($Matches.minor)"
            }
        }
    }
}
if (-not $cmakeCudaVersion) {
    $compilerMetadata = @(Get-ChildItem -LiteralPath (Join-Path $buildDirectoryPath 'CMakeFiles') -Filter 'CMakeCUDACompiler.cmake' -File -Recurse -ErrorAction SilentlyContinue)
    foreach ($metadata in $compilerMetadata) {
        $metadataText = Get-Content -LiteralPath $metadata.FullName -Raw
        if ($metadataText -match 'CMAKE_CUDA_COMPILER_VERSION\s+"(?<major>[0-9]+)\.(?<minor>[0-9]+)') {
            $cmakeCudaVersion = "$($Matches.major).$($Matches.minor)"
            break
        }
    }
}
if (-not $cmakeCudaVersion -or $cmakeCudaVersion -notmatch '^(?<major>[0-9]+)\.(?<minor>[0-9]+)') {
    throw 'The CMake build cache does not declare a CUDA compiler/toolkit version.'
}
$builtCudaVersion = "$([int]$Matches.major).$([int]$Matches.minor)"
if ($builtCudaVersion -ne $MinimumRuntimeVersion) {
    throw "Manifest minimum runtime $MinimumRuntimeVersion does not match the actual CMake CUDA build version $builtCudaVersion."
}
$cmakeArchitectures = Get-CMakeCacheValue 'CMAKE_CUDA_ARCHITECTURES' $cmakeCache
if (-not $cmakeArchitectures) { throw 'CMAKE_CUDA_ARCHITECTURES must be explicit; auto/native builds are not accepted.' }
$normalizeArchitectures = { param([string]$Value) @($Value -split ';' | ForEach-Object { $_.Trim() } | Where-Object { $_ } | Sort-Object -Unique) -join ';' }
$CudaArchitectures = & $normalizeArchitectures $CudaArchitectures
$cmakeArchitectures = & $normalizeArchitectures $cmakeArchitectures
if ($CudaArchitectures -notmatch '(^|;)86(;|$)' -or $CudaArchitectures -ne $cmakeArchitectures) {
    throw "CUDA architecture manifest must match CMAKE_CUDA_ARCHITECTURES and include RTX 3050 Ti capability 8.6. Build cache: $cmakeArchitectures; requested: $CudaArchitectures"
}
$cudaOptionName = if ($Engine -eq 'whisper.cpp') { 'GGML_CUDA' } else { 'TRANSCRIBE_CUDA' }
$cudaOption = Get-CMakeCacheValue $cudaOptionName $cmakeCache
if ($cudaOption -notin @('ON','1','TRUE')) { throw "The CMake build cache does not enable $cudaOptionName." }
$backendDlOptionName = if ($Engine -eq 'whisper.cpp') { 'GGML_BACKEND_DL' } else { 'TRANSCRIBE_GGML_BACKEND_DL' }
$backendDlOption = Get-CMakeCacheValue $backendDlOptionName $cmakeCache
if ($null -eq $backendDlOption) { throw "The CMake build cache does not declare $backendDlOptionName; backend mode cannot be inferred safely." }
$dynamicBackend = $backendDlOption -in @('ON','1','TRUE')
$sharedOptionName = if ($Engine -eq 'whisper.cpp') { 'BUILD_SHARED_LIBS' } else { 'TRANSCRIBE_BUILD_SHARED' }
$sharedOption = Get-CMakeCacheValue $sharedOptionName $cmakeCache
if ($null -eq $sharedOption) { throw "The CMake build cache does not declare $sharedOptionName." }
$sharedBuild = $sharedOption -in @('ON','1','TRUE')
if ($dynamicBackend -and -not $sharedBuild) {
    throw "$backendDlOptionName=ON requires $sharedOptionName=ON for a loadable CUDA backend."
}
if ($Engine -eq 'transcribe.cpp') {
    $ggmlShared = Get-CMakeCacheValue 'BUILD_SHARED_LIBS' $cmakeCache
    if ($null -eq $ggmlShared -or (($ggmlShared -in @('ON','1','TRUE')) -ne $sharedBuild)) {
        throw 'BUILD_SHARED_LIBS must match TRANSCRIBE_BUILD_SHARED in the pinned transcribe.cpp build.'
    }
}
$mode = if ($dynamicBackend) { 'dynamic' } else { 'static' }
$engineCommit = if ($Engine -eq 'whisper.cpp') { '96ec4d9823e9d0211944172da35f9f29134af990' } else { 'fcdf11ce393741db1bf7a84c9d3b6d74c6684866' }
$expectedGgmlTree = if ($Engine -eq 'whisper.cpp') { '95cd75075ba54801c6e80258f78719fa594fd18c' } else { 'ecd3d8ca0a60305f2be05597782071fdac5850eb' }
$actualCommit = (& git -C $sourceRootPath rev-parse HEAD 2>$null).Trim()
if ($LASTEXITCODE -ne 0 -or $actualCommit -ne $engineCommit) { throw "Source checkout commit does not match pinned $Engine commit $engineCommit." }
$actualGgmlTree = (& git -C $sourceRootPath rev-parse 'HEAD:ggml' 2>$null).Trim()
if ($LASTEXITCODE -ne 0 -or $actualGgmlTree -ne $expectedGgmlTree) { throw "Source checkout GGML tree does not match pinned identity tree:$expectedGgmlTree." }
$sourceStatus = @(& git -C $sourceRootPath status --porcelain --untracked-files=all 2>$null)
if ($LASTEXITCODE -ne 0) { throw 'Could not verify the pinned source checkout working tree.' }
if ($sourceStatus.Count -ne 0) { throw 'The pinned CUDA source checkout must be clean, including untracked files, before a build manifest can be generated.' }
$pluginName = 'none'
$pluginHash = 'none'
$pluginPath = $null
if ($dynamicBackend) {
    if (-not $Plugin) { throw "$backendDlOptionName=ON but no -Plugin was supplied." }
    if (-not (Test-Path -LiteralPath $Plugin -PathType Leaf)) {
        throw "CUDA backend plugin not found: $Plugin"
    }
    $pluginItem = Get-Item -LiteralPath $Plugin
    if (($pluginItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw 'ggml-cuda.dll must be a regular file, not a reparse point.'
    }
    if ($pluginItem.Name -cne 'ggml-cuda.dll') {
        throw 'Only the pinned ggml-cuda.dll plugin name is accepted.'
    }
    if (-not (Test-CudaPe64File -Path $pluginItem.FullName)) {
        throw 'ggml-cuda.dll must be an x64 PE32+ image.'
    }
    if ((Resolve-Path -LiteralPath $pluginItem.DirectoryName).Path -ne (Split-Path -Parent $executable)) {
        throw 'ggml-cuda.dll must be placed beside the exact CUDA executable it was built for.'
    }
    $pluginName = $pluginItem.Name
    $pluginPath = $pluginItem.FullName
    $pluginHash = (Get-FileHash -LiteralPath $Plugin -Algorithm SHA256).Hash.ToLowerInvariant()
}
else {
    if ($Plugin) { throw "$backendDlOptionName=OFF but -Plugin was supplied; static and dynamic backend modes cannot be mixed." }
    if (Test-Path -LiteralPath (Join-Path $applicationDirectory 'ggml-cuda.dll') -PathType Leaf) {
        throw 'ggml-cuda.dll exists beside the executable although the CMake cache selects a static backend.'
    }
}

$executableItem = Get-Item -LiteralPath $executable -Force
if (($executableItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0 -or
    -not (Test-CudaPe64File -Path $executable)) {
    throw 'The CUDA executable must be a regular x64 PE32+ file.'
}

$runtimeNames = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
$runtimeDllIndex = [System.Collections.Generic.Dictionary[string,object]]::new([System.StringComparer]::OrdinalIgnoreCase)
$runtimeDllPaths = [System.Collections.Generic.Dictionary[string,string]]::new([System.StringComparer]::OrdinalIgnoreCase)
foreach ($dll in (Get-ChildItem -LiteralPath $runtimeRootPath -Filter '*.dll' -File -Recurse -Force -ErrorAction Stop)) {
    if (($dll.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0 -or
        $dll.FullName.IndexOf(([IO.Path]::DirectorySeparatorChar + '.whisperdesktop-runtime-stage' + [IO.Path]::DirectorySeparatorChar), [StringComparison]::OrdinalIgnoreCase) -ge 0) { continue }
    if (-not $runtimeDllIndex.ContainsKey($dll.Name)) {
        $runtimeDllIndex[$dll.Name] = [System.Collections.Generic.List[string]]::new()
    }
    $runtimeDllIndex[$dll.Name].Add($dll.FullName)
}
foreach ($name in $RuntimeDlls) {
    if (-not (Test-CudaSafeDllName $name)) {
        throw "Unsafe CUDA runtime DLL name: $name"
    }
    if (-not $runtimeNames.Add($name)) { throw "Duplicate CUDA runtime allowlist entry: $name" }
    if (Test-Path -LiteralPath (Join-Path $applicationDirectory $name) -PathType Leaf) {
        throw "CUDA runtime DLL $name must not shadow the selected runtime from the engine directory."
    }
    $matches = if ($runtimeDllIndex.ContainsKey($name)) { @($runtimeDllIndex[$name].ToArray()) } else { @() }
    if ($matches.Count -ne 1) {
        throw "Expected exactly one non-reparse copy of $name recursively under the selected CUDA runtime folder; found $($matches.Count)."
    }
    if (-not (Test-CudaPe64File -Path $matches[0])) {
        throw "$name is not a valid x64 PE32+ image."
    }
    $dllVersion = Get-CudaRuntimeVersionFromFile -Path $matches[0]
    if (-not (Test-CudaRuntimeVersionAtLeast -Actual $dllVersion -Required ([Version]::Parse($MinimumRuntimeVersion)))) {
        throw "$name CUDA version $dllVersion is older than the executable's required CUDA runtime $MinimumRuntimeVersion."
    }
    $runtimeDllPaths[$name] = $matches[0]
}
if ($runtimeNames.Count -eq 0) { throw 'At least one explicit CUDA runtime DLL must be declared.' }
$coreRuntimeNames = @('cudart64_12.dll','cublas64_12.dll','cublasLt64_12.dll')
foreach ($requiredName in $coreRuntimeNames) {
    if (-not $runtimeNames.Contains($requiredName)) {
        throw "The pinned Windows CUDA build allowlist must explicitly include $requiredName."
    }
}

$dynamicNames = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
foreach ($name in $DynamicDlls) {
    if (-not (Test-CudaSafeDllName $name)) {
        throw "Unsafe explicitly dynamic CUDA DLL name: $name"
    }
    if (-not $runtimeNames.Contains($name)) {
        throw "Explicit dynamic dependency $name must also be present in the runtime DLL allowlist."
    }
    if (-not $dynamicNames.Add($name)) { throw "Duplicate explicit dynamic CUDA DLL entry: $name" }
}

# Every non-CUDA DLL beside the executable is an engine-build companion. Pin its
# hash here so the runtime resolver cannot accidentally satisfy a GGML import with
# an unrelated ggml-base.dll / ggml-cpu DLL from the user's llama.cpp folder.
$engineDllEntries = [System.Collections.Generic.List[string]]::new()
$engineDllPaths = [System.Collections.Generic.Dictionary[string,string]]::new([System.StringComparer]::OrdinalIgnoreCase)
foreach ($dll in (Get-ChildItem -LiteralPath $applicationDirectory -Filter '*.dll' -File | Sort-Object Name)) {
    if ($dll.Name -ieq $pluginName -or $runtimeNames.Contains($dll.Name)) { continue }
    if (-not (Test-CudaSafeDllName $dll.Name)) {
        throw "Unsafe engine companion DLL name: $($dll.Name)"
    }
    if ($dll.Name -ieq 'nvcuda.dll' -or $dll.Name -match '^(?i:cudart|cublas|nvrtc|nvjitlink|nvtoolsext|nvtx|cufft|curand|cusolver|cusparse|npp|nvjpeg|nvblas).*\.dll$') {
        throw "CUDA runtime DLL $($dll.Name) must be declared in the runtime allowlist and supplied from the selected runtime folder, not the engine directory."
    }
    if (($dll.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw "Engine companion DLL is a reparse point: $($dll.FullName)"
    }
    if (-not (Test-CudaPe64File -Path $dll.FullName)) {
        throw "Engine companion DLL is not a valid x64 PE32+ image: $($dll.FullName)"
    }
    $hash = (Get-FileHash -LiteralPath $dll.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    $engineDllEntries.Add("$($dll.Name):$hash")
    $engineDllPaths[$dll.Name] = $dll.FullName
}
$engineDlls = if ($engineDllEntries.Count -eq 0) { 'none' } else { $engineDllEntries -join ';' }
$runtimeDllNames = @($runtimeNames | ForEach-Object { $_.ToLowerInvariant() } | Sort-Object -Unique)
$dynamicDllNames = if ($dynamicNames.Count -eq 0) { 'none' } else { @($dynamicNames | ForEach-Object { $_.ToLowerInvariant() } | Sort-Object -Unique) -join ';' }

# Generate the exact transitive runtime dependency closure from static imports,
# delay imports and explicitly declared LoadLibrary dependencies. Only names in
# this closure are staged by the application; the rest of the selected runtime
# folder is never exposed to the child process.
$runtimeClosure = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
$visitedImages = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
$pendingImages = [System.Collections.Generic.Queue[string]]::new()
$pendingImages.Enqueue($executable)
if ($pluginPath) { $pendingImages.Enqueue($pluginPath) }
foreach ($enginePath in $engineDllPaths.Values) { $pendingImages.Enqueue($enginePath) }
foreach ($dynamicName in $dynamicNames) {
    if (-not $runtimeDllPaths.ContainsKey($dynamicName)) { throw "Explicit dynamic dependency is missing from the selected runtime folder: $dynamicName" }
    $runtimeClosure.Add($dynamicName) | Out-Null
    $pendingImages.Enqueue($runtimeDllPaths[$dynamicName])
}
$systemDirectory = Join-Path $env:windir 'System32'
while ($pendingImages.Count -gt 0) {
    $imagePath = $pendingImages.Dequeue()
    $canonicalImage = (Resolve-Path -LiteralPath $imagePath).Path
    if (-not $visitedImages.Add($canonicalImage)) { continue }
    if (-not (Test-CudaPe64File -Path $canonicalImage)) { throw "A CUDA dependency-closure image is not x64 PE32+: $canonicalImage" }
    foreach ($dependency in (Get-CudaPeImports -Path $canonicalImage)) {
        $name = [string]$dependency.Name
        if (-not (Test-CudaSafeDllName $name)) { throw "Unsafe or non-DLL PE dependency name '$name' in $canonicalImage" }
        $lowerName = $name.ToLowerInvariant()
        if ($lowerName.StartsWith('api-ms-win-') -or $lowerName.StartsWith('ext-ms-win-')) { continue }
        if ($lowerName -eq 'nvcuda.dll') {
            $driverPath = Join-Path $systemDirectory $name
            if (Test-Path -LiteralPath $driverPath -PathType Leaf) {
                if (-not (Test-CudaPe64File -Path $driverPath)) { throw 'The NVIDIA display-driver nvcuda.dll in System32 is not x64 PE32+.' }
            }
            continue
        }
        if ($pluginPath -and $name -ieq $pluginName) {
            $pendingImages.Enqueue($pluginPath)
            continue
        }
        if ($engineDllPaths.ContainsKey($name)) {
            $pendingImages.Enqueue($engineDllPaths[$name])
            continue
        }
        $systemCandidate = Join-Path $systemDirectory $name
        if (Test-Path -LiteralPath $systemCandidate -PathType Leaf) {
            if ($runtimeDllPaths.ContainsKey($name) -or $name -match '^(?i:cudart|cublas|nvrtc|nvjitlink|nvtoolsext|nvtx|cufft|curand|cusolver|cusparse|npp|nvjpeg|nvblas).*\.dll$') {
                throw "CUDA runtime dependency $name cannot be satisfied by System32; it must come from the selected allowlisted runtime folder."
            }
            if (-not (Test-CudaPe64File -Path $systemCandidate)) { throw "System dependency is not x64 PE32+: $systemCandidate" }
            continue
        }
        if ($runtimeDllPaths.ContainsKey($name)) {
            $runtimeClosure.Add($lowerName) | Out-Null
            $pendingImages.Enqueue($runtimeDllPaths[$name])
            continue
        }
        if ($runtimeDllIndex.ContainsKey($name)) {
            throw "Dependency $name exists in the selected CUDA runtime folder but is not in runtime_dlls allowlist."
        }
        if ($name -match '^(?i:cudart|cublas|nvrtc|nvjitlink|nvtoolsext|nvtx|cufft|curand|cusolver|cusparse|npp|nvjpeg|nvblas).*\.dll$') {
            throw "CUDA runtime dependency $name is not explicitly allowlisted."
        }
        throw "Unresolved static/delay CUDA engine dependency: $name (referenced by $canonicalImage)"
    }
}
if ($runtimeClosure.Count -eq 0) { throw 'The executable/plugin import closure contains no allowlisted CUDA runtime dependency.' }
$coreClosure = @($coreRuntimeNames | Where-Object { $runtimeClosure.Contains($_) })
if ($coreClosure.Count -eq 0) { throw 'The executable/plugin import closure does not reach cudart, cuBLAS or cuBLASLt.' }
$runtimeClosureNames = @($runtimeClosure | ForEach-Object { $_.ToLowerInvariant() } | Sort-Object -Unique)

$manifest = @(
    'format=WhisperDesktop-CUDA-Backend-v4'
    "engine=$Engine"
    "engine_commit=$engineCommit"
    "ggml_identity=$ggmlIdentity"
    "mode=$mode"
    "executable_sha256=$executableHash"
    "plugin=$pluginName"
    "plugin_sha256=$pluginHash"
    "engine_dlls=$engineDlls"
    "cuda_architectures=$CudaArchitectures"
    "cuda_min_runtime=$MinimumRuntimeVersion"
    "runtime_dlls=$($runtimeDllNames -join ';')"
    "dynamic_dlls=$dynamicDllNames"
    "runtime_closure=$($runtimeClosureNames -join ';')"
) -join "`n"

$outputDirectory = (Resolve-Path -LiteralPath (Split-Path -Parent $manifestPath)).Path.TrimEnd('\')
if (-not $outputDirectory.Equals($applicationDirectory.TrimEnd('\'), [StringComparison]::OrdinalIgnoreCase)) {
    throw 'cuda-backend.manifest must be written beside the executable and its engine companion DLLs.'
}

if ((Test-Path -LiteralPath $manifestPath -PathType Leaf) -and
    ((Get-Item -LiteralPath $manifestPath).Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
    throw 'The existing CUDA backend manifest path is a reparse point.'
}
[System.IO.File]::WriteAllText($manifestPath, $manifest + "`n", [System.Text.UTF8Encoding]::new($false))
Write-Host "Wrote pinned CUDA build identity: $manifestPath"
Write-Host "Engine: $Engine ($engineCommit)"
Write-Host "Backend: $mode; runtime DLL allowlist: $($runtimeNames -join ', '); dependency closure: $($runtimeClosureNames -join ', ')"
