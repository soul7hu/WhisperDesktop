[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)]
    [ValidateSet('whisper.cpp','transcribe.cpp')]
    [string] $Engine,

    [Parameter(Mandatory=$true)]
    [string] $SourceRoot,

    [string] $BuildDirectory,

    [string] $PrebuiltBuildInfo,

    [string] $PrebuiltBundle,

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

# MinimumRuntimeVersion is the application's supported runtime floor. For a
# locally compiled backend it must also match the CUDA build toolkit. For a
# verified official prebuilt release, keep the build toolkit and upstream
# runtime floor as separate provenance fields; do not pretend they are equal.

$ErrorActionPreference = 'Stop'
Import-Module Microsoft.PowerShell.Utility -Force
Import-Module (Join-Path $PSScriptRoot 'CudaRuntimeVersion.psm1') -Force
Import-Module (Join-Path $PSScriptRoot 'CudaNativeBundleContract.psm1') -Force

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
$runtimeRootItem = Get-Item -LiteralPath $runtimeRootPath -Force
if (-not $runtimeRootItem.PSIsContainer) { throw 'The selected CUDA runtime root must be a directory.' }
if ($MinimumRuntimeVersion -notmatch '^(?<major>[0-9]+)\.(?<minor>[0-9]+)$') {
    throw 'MinimumRuntimeVersion must be the application runtime floor as a major.minor value (for example 12.4).'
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
$executableItem = Get-Item -LiteralPath $executable -Force
if ($executableItem.PSIsContainer -or
    ($executableItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
    throw 'The CUDA executable must be a regular file, not a reparse point.'
}
$executableHash = (Get-FileHash -LiteralPath $executable -Algorithm SHA256).Hash.ToLowerInvariant()
$applicationDirectory = Split-Path -Parent $executable
$applicationDirectoryItem = Get-Item -LiteralPath $applicationDirectory -Force
if (-not $applicationDirectoryItem.PSIsContainer -or
    ($applicationDirectoryItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
    throw 'The CUDA engine directory must be a regular directory, not a reparse point.'
}
$manifestPath = if ([string]::IsNullOrWhiteSpace($OutputPath)) {
    Join-Path $applicationDirectory 'cuda-backend.manifest'
} else {
    [IO.Path]::GetFullPath($OutputPath)
}
if ([IO.Path]::GetFileName($manifestPath) -cne 'cuda-backend.manifest') {
    throw 'OutputPath must name cuda-backend.manifest.'
}
$expectedManifestPath = Join-Path $applicationDirectory 'cuda-backend.manifest'
if (-not $manifestPath.Equals([IO.Path]::GetFullPath($expectedManifestPath), [StringComparison]::OrdinalIgnoreCase)) {
    throw 'cuda-backend.manifest must be published beside the authenticated executable so the application resolver can find it.'
}
$sourceRootPath = (Resolve-Path -LiteralPath $SourceRoot).Path.TrimEnd('\')
$sourceRootItem = Get-Item -LiteralPath $sourceRootPath -Force
if (-not $sourceRootItem.PSIsContainer -or
    ($sourceRootItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
    throw 'The pinned CUDA source root must be a regular directory, not a reparse point.'
}
$engineCommit = if ($Engine -eq 'whisper.cpp') { '96ec4d9823e9d0211944172da35f9f29134af990' } else { 'fcdf11ce393741db1bf7a84c9d3b6d74c6684866' }
$expectedGgmlTree = if ($Engine -eq 'whisper.cpp') { '95cd75075ba54801c6e80258f78719fa594fd18c' } else { 'ecd3d8ca0a60305f2be05597782071fdac5850eb' }
$normalizeArchitectures = { param([string]$Value) @($Value -split ';' | ForEach-Object { $_.Trim() } | Where-Object { $_ } | Sort-Object -Unique) -join ';' }
$CudaArchitectures = & $normalizeArchitectures $CudaArchitectures
$isOfficialPrebuilt = -not [string]::IsNullOrWhiteSpace($PrebuiltBuildInfo)
$provenanceFields = @{}
if ($isOfficialPrebuilt) {
    if ($Engine -ne 'transcribe.cpp') { throw 'Official prebuilt provenance is currently pinned only for transcribe.cpp v0.6.0.' }
    if (-not [string]::IsNullOrWhiteSpace($BuildDirectory)) { throw 'Prebuilt provenance and a local CMake BuildDirectory cannot be combined.' }
    if ([string]::IsNullOrWhiteSpace($PrebuiltBundle) -or -not (Test-Path -LiteralPath $PrebuiltBundle -PathType Leaf)) {
        throw 'PrebuiltBundle must identify the already-present official native archive; downloads are not performed by this writer.'
    }
    $buildInfoPath = (Resolve-Path -LiteralPath $PrebuiltBuildInfo).Path
    $bundlePath = (Resolve-Path -LiteralPath $PrebuiltBundle).Path
    foreach ($inputFile in @($buildInfoPath, $bundlePath)) {
        $inputItem = Get-Item -LiteralPath $inputFile -Force
        if ($inputItem.PSIsContainer -or ($inputItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw "Official prebuilt provenance inputs must be regular files, not directories or reparse points: $inputFile"
        }
    }
    $buildInfo = Get-Content -LiteralPath $buildInfoPath -Raw | ConvertFrom-Json
    $bundleItem = Get-Item -LiteralPath $bundlePath
    $bundleHash = (Get-FileHash -LiteralPath $bundlePath -Algorithm SHA256).Hash.ToLowerInvariant()
    $expectedBundleHash = '6478edc9fba3c0be3b7c8b53a657624175b61a10acbc3680ec4507f70f855246'
    if ($bundleItem.Name -cne 'transcribe-native-0.6.0-windows-x86_64-cuda.tar.gz' -or
        $bundleItem.Length -ne 260549781 -or $bundleHash -cne $expectedBundleHash) {
        throw 'The prebuilt archive does not match the pinned official transcribe.cpp v0.6.0 Windows CUDA bundle.'
    }
    if ($buildInfo.engine -cne 'transcribe.cpp' -or $buildInfo.version -cne '0.6.0' -or
        $buildInfo.source_commit -cne 'fcdf11ce393741db1bf7a84c9d3b6d74c6684866' -or
        $buildInfo.ggml_tree -cne 'ecd3d8ca0a60305f2be05597782071fdac5850eb' -or
        $buildInfo.ggml_upstream_commit -cne '2ca32666e16586ff4e8008b8c92f2e534b8e4f51' -or
        $buildInfo.ggml_patch_count -ne 6 -or
        $buildInfo.official_native_bundle -cne $bundleItem.Name -or
        $buildInfo.official_native_bundle_sha256 -cne $expectedBundleHash -or
        $buildInfo.official_native_bundle_size -ne 260549781 -or
        $buildInfo.official_cuda_build_toolkit -cne '12.9.0' -or
        $buildInfo.declared_cuda_runtime_minimum -cne '12.1' -or
        $buildInfo.bundle_asset -cne 'windows-x86_64-cuda' -or
        $buildInfo.official_contract.version -cne '0.6.0' -or
        $buildInfo.official_contract.header_hash -cne 'bbf5386cbd965136' -or
        $buildInfo.official_contract.lane -ne $null -or
        [string]::Join(',', @($buildInfo.official_contract.backends)) -cne 'cuda,vulkan,cpu' -or
        $buildInfo.cuda_runtime_dlls_bundled -ne $false -or
        $buildInfo.model_weights_bundled -ne $false -or
        $buildInfo.silero_vad_model_bundled -ne $false) {
        throw 'The build-info provenance does not match the pinned official transcribe.cpp v0.6.0 CUDA bundle contract.'
    }
    $expectedArchitectures = '75;80;86;89;90'
    $actualArchitectures = & $normalizeArchitectures ([string]::Join(';', @($buildInfo.cuda_architectures)))
    if ($actualArchitectures -cne $expectedArchitectures -or $CudaArchitectures -cne $expectedArchitectures) {
        throw "Official CUDA architecture provenance must be $expectedArchitectures; found build-info=$actualArchitectures requested=$CudaArchitectures."
    }
    if ($buildInfo.staged_backends -notcontains 'cuda' -or $buildInfo.staged_backends -notcontains 'cpu') {
        throw 'The official native bundle build-info must identify the staged CPU and CUDA backends.'
    }
    $upstreamText = Get-Content -LiteralPath (Join-Path $sourceRootPath 'ggml\UPSTREAM') -Raw
    if ($upstreamText -notmatch '(?m)^sha:\s+2ca32666e16586ff4e8008b8c92f2e534b8e4f51\s*$') {
        throw 'The pinned transcribe.cpp source checkout has a different GGML upstream commit.'
    }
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
        throw 'The pinned transcribe.cpp GGML downstream patch list/order does not match the official bundle provenance.'
    }
    $expectedNativeDllHashes = @{
        'transcribe.dll' = 'd9234957f00818c099453f0eb900de385fd12a236349ec602755703cbc82c50a'
        'ggml.dll' = '83dd7e54f74daba793064e72e16773006fc6cdd06cdf65b722e92b5eac4b5583'
        'ggml-base.dll' = 'd8f06a0a82bd0f899d42876c54aca52e1d794bb22bea2850e9d571c275313889'
        'ggml-cpu.dll' = 'a0fabf134cb7d755534ae552f8cebd113c0f7a2947d8e5721e43db0b74eea09f'
        'ggml-cuda.dll' = 'e2ec487def48f15f1993c8a562efdf588455f7f66a118538859949b5e0ef866b'
    }
    Assert-CudaNativeBundleDllSet -Root $applicationDirectory -ExpectedDllNames @($expectedNativeDllHashes.Keys)
    $expectedDlls = @('transcribe-cli.exe') + @($expectedNativeDllHashes.Keys)
    foreach ($name in $expectedDlls) {
        $path = Join-Path $applicationDirectory $name
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Official transcribe CUDA build is missing $name beside the executable." }
        $expectedHash = $buildInfo.dll_sha256.PSObject.Properties[$name].Value
        if ($expectedHash -notmatch '^[0-9a-f]{64}$' -or
            (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() -cne $expectedHash) {
            throw "Official transcribe CUDA file does not match the exact build-info SHA-256: $name"
        }
        if ($expectedNativeDllHashes.ContainsKey($name) -and $expectedHash -cne $expectedNativeDllHashes[$name]) {
            throw "Official transcribe CUDA DLL hash differs from the pinned v0.6.0 archive content: $name"
        }
    }
    if ($executable -cne (Join-Path $applicationDirectory 'transcribe-cli.exe')) {
        throw 'The official prebuilt manifest executable must be the pinned transcribe-cli.exe.'
    }
    $mode = 'dynamic'
    $dynamicBackend = $true
    $sharedBuild = $true
    $backendDlOptionName = 'TRANSCRIBE_GGML_BACKEND_DL'
    $Plugin = Join-Path $applicationDirectory 'ggml-cuda.dll'
    $provenanceFields = @{
        provenance = 'official-release'
        cuda_build_toolkit = '12.9.0'
        cuda_upstream_min_runtime = '12.1'
        bundle_sha256 = $expectedBundleHash
        bundle_size = '260549781'
        bundle_version = '0.6.0'
        bundle_header_hash = 'bbf5386cbd965136'
        bundle_asset = 'windows-x86_64-cuda'
        bundle_contract_lane = 'none'
    }
}
else {
    if (-not [string]::IsNullOrWhiteSpace($PrebuiltBundle)) { throw 'PrebuiltBundle requires PrebuiltBuildInfo and cannot be mixed with a local CMake build.' }
    if ([string]::IsNullOrWhiteSpace($BuildDirectory)) { throw 'BuildDirectory is required for a locally compiled CUDA backend.' }
    $buildDirectoryPath = (Resolve-Path -LiteralPath $BuildDirectory).Path.TrimEnd('\')
    $buildDirectoryItem = Get-Item -LiteralPath $buildDirectoryPath -Force
    if (-not $buildDirectoryItem.PSIsContainer -or
        ($buildDirectoryItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw 'The CUDA CMake build directory must be a regular directory, not a reparse point.'
    }
    if (-not (Test-Path -LiteralPath (Join-Path $buildDirectoryPath 'CMakeCache.txt') -PathType Leaf)) {
        throw "CMakeCache.txt was not found in the declared CUDA build directory: $buildDirectoryPath"
    }
$cmakeCacheItem = Get-Item -LiteralPath (Join-Path $buildDirectoryPath 'CMakeCache.txt') -Force
if (($cmakeCacheItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
    throw 'CMakeCache.txt must be a regular file, not a reparse point.'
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
}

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
foreach ($dll in (Get-CudaRuntimeDllInventory -Root $runtimeRootPath)) {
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
    [string[]]$runtimeMatches = @()
    if ($runtimeDllIndex.ContainsKey($name)) {
        $runtimeMatches = [string[]]$runtimeDllIndex[$name].ToArray()
    }
    if ($runtimeMatches.Count -ne 1) {
        throw "Expected exactly one non-reparse copy of $name recursively under the selected CUDA runtime folder; found $($runtimeMatches.Count)."
    }
    if (-not (Test-CudaPe64File -Path $runtimeMatches[0])) {
        throw "$name is not a valid x64 PE32+ image."
    }
    $dllVersion = Get-CudaRuntimeVersionFromFile -Path $runtimeMatches[0]
    if (-not (Test-CudaRuntimeVersionAtLeast -Actual $dllVersion -Required ([Version]::Parse($MinimumRuntimeVersion)))) {
        throw "$name CUDA version $dllVersion is older than the executable's required CUDA runtime $MinimumRuntimeVersion."
    }
    $runtimeDllPaths[$name] = $runtimeMatches[0]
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
    $(if ($isOfficialPrebuilt) { 'format=WhisperDesktop-CUDA-Backend-v5' } else { 'format=WhisperDesktop-CUDA-Backend-v4' })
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
)
foreach ($key in @($provenanceFields.Keys | Sort-Object)) {
    $manifest += "$key=$($provenanceFields[$key])"
}
$manifest = $manifest -join "`n"

$outputDirectory = (Resolve-Path -LiteralPath (Split-Path -Parent $manifestPath)).Path.TrimEnd('\')
if (-not $outputDirectory.Equals($applicationDirectory.TrimEnd('\'), [StringComparison]::OrdinalIgnoreCase)) {
    throw 'cuda-backend.manifest must be written beside the executable and its engine companion DLLs.'
}

$manifestTempPath = "$manifestPath.$PID.$([Guid]::NewGuid().ToString('N')).tmp"
$manifestPublished = $false
$manifestTempCreated = $false
$manifestStream = $null
try {
    $manifestStream = [System.IO.File]::Open($manifestTempPath, [System.IO.FileMode]::CreateNew, [System.IO.FileAccess]::Write, [System.IO.FileShare]::None)
    $manifestTempCreated = $true
    $manifestWriter = [System.IO.StreamWriter]::new($manifestStream, [System.Text.UTF8Encoding]::new($false))
    try { $manifestWriter.Write($manifest + "`n") }
    finally { $manifestWriter.Dispose() }
    $manifestStream = $null
    [System.IO.File]::Move($manifestTempPath, $manifestPath)
    $manifestPublished = $true
}
finally {
    if ($manifestStream) { $manifestStream.Dispose() }
    if ($manifestTempCreated -and -not $manifestPublished -and (Test-Path -LiteralPath $manifestTempPath -PathType Leaf)) {
        [System.IO.File]::Delete($manifestTempPath)
    }
}
Write-Host "Wrote pinned CUDA build identity: $manifestPath"
Write-Host "Engine: $Engine ($engineCommit)"
Write-Host "Backend: $mode; runtime DLL allowlist: $($runtimeNames -join ', '); dependency closure: $($runtimeClosureNames -join ', ')"
