[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$SourceRoot,
    [Parameter(Mandatory = $true)]
    [string]$BuildDirectory,
    [Parameter(Mandatory = $true)]
    [string]$RuntimeRoot,
    [Parameter(Mandatory = $true)]
    [string]$CudaArchitectures,
    [Parameter(Mandatory = $true)]
    [string]$MinimumRuntimeVersion,
    [Parameter(Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string[]]$RuntimeDlls,
    [string[]]$DynamicDlls = @(),
    [string]$Configuration = 'Release',
    [string]$CMakePath
)

# This build contract is covered by the external CUDA GitHub Actions workflow.
$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot '..\Tools\CudaRuntimeVersion.psm1') -Force

$expectedCommit = '96ec4d9823e9d0211944172da35f9f29134af990'
$expectedGgmlTree = '95cd75075ba54801c6e80258f78719fa594fd18c'
$sourcePath = (Resolve-Path -LiteralPath $SourceRoot).Path.TrimEnd('\')
$buildPath = (Resolve-Path -LiteralPath $BuildDirectory).Path.TrimEnd('\')
$runtimePath = (Resolve-Path -LiteralPath $RuntimeRoot).Path.TrimEnd('\')

foreach ($entry in @(@($sourcePath, 'source'), @($buildPath, 'build'), @($runtimePath, 'runtime'))) {
    $item = Get-Item -LiteralPath $entry[0] -Force
    if (-not $item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw "The selected CUDA $($entry[1]) root must be an existing regular directory, not a reparse point: $($entry[0])"
    }
}

if (-not (Test-Path -LiteralPath (Join-Path $sourcePath 'CMakeLists.txt') -PathType Leaf) -or
    -not (Test-Path -LiteralPath (Join-Path $sourcePath 'ggml\CMakeLists.txt') -PathType Leaf)) {
    throw "Not a whisper.cpp source checkout: $sourcePath"
}
$actualCommit = (& git -C $sourcePath rev-parse HEAD 2>$null).Trim().ToLowerInvariant()
if ($LASTEXITCODE -ne 0 -or $actualCommit -cne $expectedCommit) {
    throw "whisper.cpp source must be pinned at $expectedCommit; found $actualCommit"
}
$actualGgmlTree = (& git -C $sourcePath rev-parse 'HEAD:ggml' 2>$null).Trim().ToLowerInvariant()
if ($LASTEXITCODE -ne 0 -or $actualGgmlTree -cne $expectedGgmlTree) {
    throw "whisper.cpp GGML tree must be $expectedGgmlTree; found $actualGgmlTree"
}
$sourceStatus = @(& git -C $sourcePath status --porcelain --untracked-files=all 2>$null)
if ($LASTEXITCODE -ne 0 -or $sourceStatus.Count -ne 0) {
    throw 'The pinned whisper.cpp source checkout must be clean, including untracked files.'
}

$cachePath = Join-Path $buildPath 'CMakeCache.txt'
if (-not (Test-Path -LiteralPath $cachePath -PathType Leaf)) {
    throw "BuildDirectory must be an already-configured CMake build tree; CMakeCache.txt is missing: $buildPath"
}
$cacheItem = Get-Item -LiteralPath $cachePath -Force
if (($cacheItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
    throw 'CMakeCache.txt must be a regular file, not a reparse point.'
}
$cache = Get-Content -LiteralPath $cachePath -Raw
function Get-CudaCMakeCacheValue([string]$Name) {
    $match = [regex]::Match($cache, "(?m)^$([regex]::Escape($Name)):[^=]*=(.*)$")
    if (-not $match.Success) { return $null }
    return $match.Groups[1].Value.Trim()
}
$cmakeHome = Get-CudaCMakeCacheValue 'CMAKE_HOME_DIRECTORY'
if (-not $cmakeHome -or -not ([IO.Path]::GetFullPath($cmakeHome).TrimEnd('\')).Equals($sourcePath, [StringComparison]::OrdinalIgnoreCase)) {
    throw 'The configured CMake source directory does not match the pinned whisper.cpp checkout.'
}
$architectures = @($CudaArchitectures -split ';' | ForEach-Object { $_.Trim() } | Where-Object { $_ } | Sort-Object -Unique) -join ';'
$cachedArchitectures = @((Get-CudaCMakeCacheValue 'CMAKE_CUDA_ARCHITECTURES') -split ';' | ForEach-Object { $_.Trim() } | Where-Object { $_ } | Sort-Object -Unique) -join ';'
if ($architectures -notmatch '(^|;)86(;|$)' -or $architectures -cne $cachedArchitectures) {
    throw "CMAKE_CUDA_ARCHITECTURES must exactly match the requested list and include SM 8.6; cache='$cachedArchitectures', requested='$architectures'."
}
if ((Get-CudaCMakeCacheValue 'GGML_CUDA') -notin @('ON', '1', 'TRUE')) {
    throw 'The configured CMake build does not enable GGML_CUDA.'
}
$vulkanOption = Get-CudaCMakeCacheValue 'GGML_VULKAN'
if ($vulkanOption -notin @('OFF', '0', 'FALSE')) {
    throw "The classic CUDA build must explicitly disable GGML_VULKAN; cache='$vulkanOption'."
}
$backendDlOption = Get-CudaCMakeCacheValue 'GGML_BACKEND_DL'
$sharedBuildOption = Get-CudaCMakeCacheValue 'BUILD_SHARED_LIBS'
if ($null -eq $backendDlOption -or $null -eq $sharedBuildOption) {
    throw 'The CMake cache must explicitly declare GGML_BACKEND_DL and BUILD_SHARED_LIBS.'
}
if ($backendDlOption -in @('ON', '1', 'TRUE') -and $sharedBuildOption -notin @('ON', '1', 'TRUE')) {
    throw 'GGML_BACKEND_DL=ON requires BUILD_SHARED_LIBS=ON.'
}
foreach ($requiredRuntimeDll in @('cudart64_12.dll', 'cublas64_12.dll', 'cublasLt64_12.dll')) {
    if ($RuntimeDlls -notcontains $requiredRuntimeDll) {
        throw "The classic CUDA runtime allowlist must explicitly include $requiredRuntimeDll."
    }
}

$cmakeCudaVersion = Get-CudaCMakeCacheValue 'CMAKE_CUDA_COMPILER_VERSION'
if (-not $cmakeCudaVersion) { $cmakeCudaVersion = Get-CudaCMakeCacheValue 'CUDAToolkit_VERSION' }
if (-not $cmakeCudaVersion) {
    # CMake keeps CMAKE_CUDA_COMPILER_VERSION as a configure-time variable,
    # not necessarily a CMakeCache entry. Query the exact compiler selected
    # by the configured build tree before falling back to generated metadata.
    $cudaCompiler = Get-CudaCMakeCacheValue 'CMAKE_CUDA_COMPILER'
    if ($cudaCompiler) {
        if (-not [IO.Path]::IsPathRooted($cudaCompiler)) { $cudaCompiler = Join-Path $buildPath $cudaCompiler }
        if (Test-Path -LiteralPath $cudaCompiler -PathType Leaf) {
            $compilerOutput = (& $cudaCompiler --version 2>&1 | Out-String)
            if ($compilerOutput -match 'release\s+(?<major>[0-9]+)\.(?<minor>[0-9]+)') {
                $cmakeCudaVersion = "$($Matches.major).$($Matches.minor)"
            }
        }
    }
}
if (-not $cmakeCudaVersion) {
    $compilerMetadata = @(Get-ChildItem -LiteralPath (Join-Path $buildPath 'CMakeFiles') -Filter 'CMakeCUDACompiler.cmake' -File -Recurse -ErrorAction SilentlyContinue)
    foreach ($metadata in $compilerMetadata) {
        $metadataText = Get-Content -LiteralPath $metadata.FullName -Raw
        if ($metadataText -match 'CMAKE_CUDA_COMPILER_VERSION\s+"(?<major>[0-9]+)\.(?<minor>[0-9]+)') {
            $cmakeCudaVersion = "$($Matches.major).$($Matches.minor)"
            break
        }
    }
}
if (-not $cmakeCudaVersion -or $cmakeCudaVersion -notmatch '^(?<major>[0-9]+)\.(?<minor>[0-9]+)') {
    throw 'The configured CMake build tree does not expose a readable CUDA compiler/toolkit version.'
}
$cachedRuntimeFloor = "$([int]$Matches.major).$([int]$Matches.minor)"
if ($cachedRuntimeFloor -cne $MinimumRuntimeVersion) {
    throw "MinimumRuntimeVersion must match the configured CUDA toolkit $cachedRuntimeFloor; requested $MinimumRuntimeVersion."
}

# Inspect the selected runtime tree before invoking CMake. The shared manifest
# writer repeats this check and verifies the exact transitive dependency closure.
$runtimeInventory = @(Get-CudaRuntimeDllInventory -Root $runtimePath)
foreach ($name in $RuntimeDlls) {
    $matches = @($runtimeInventory | Where-Object { $_.Name -ieq $name })
    if ($matches.Count -ne 1) {
        throw "Expected exactly one $name recursively under the selected CUDA runtime folder; found $($matches.Count)."
    }
}

if ([string]::IsNullOrWhiteSpace($CMakePath)) {
    $CMakePath = (Get-Command cmake.exe -ErrorAction Stop).Source
}
elseif (-not (Test-Path -LiteralPath $CMakePath -PathType Leaf)) {
    throw "The selected CMake executable does not exist: $CMakePath"
}

$existingManifests = @(Get-ChildItem -LiteralPath $buildPath -Filter 'cuda-backend.manifest' -File -Recurse -Force -ErrorAction Stop)
if ($existingManifests.Count -ne 0) {
    throw "Refusing to build over a CMake tree that already contains a CUDA backend manifest: $($existingManifests[0].FullName)"
}

# Build only from the already-configured tree. This script never runs CMake
# configure step, FetchContent, package restore, or any external retrieval.
$buildArguments = @('--build', $buildPath, '--config', $Configuration, '--target', 'whisper-cli', '--parallel')
& $CMakePath @buildArguments
if ($LASTEXITCODE -ne 0) { throw "The pinned whisper.cpp CUDA build failed with exit code $LASTEXITCODE." }

$executables = @(Get-ChildItem -LiteralPath $buildPath -Filter 'whisper-cli.exe' -File -Recurse -Force -ErrorAction Stop |
    Where-Object { ($_.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0 })
if ($executables.Count -gt 1) {
    $releaseExecutables = @($executables | Where-Object { $_.FullName -match '(?i)[\\/]Release[\\/]' })
    if ($releaseExecutables.Count -eq 1) { $executables = $releaseExecutables }
}
if ($executables.Count -ne 1) {
    throw "Expected exactly one whisper-cli.exe in the configured build tree (or one unambiguous Release output); found $($executables.Count)."
}
$executable = $executables[0].FullName
$manifestPath = Join-Path $executables[0].DirectoryName 'cuda-backend.manifest'
if (Test-Path -LiteralPath $manifestPath -PathType Leaf) {
    throw "Refusing to overwrite an existing CUDA backend manifest: $manifestPath"
}
$plugin = Join-Path $executables[0].DirectoryName 'ggml-cuda.dll'
$backendDl = Get-CudaCMakeCacheValue 'GGML_BACKEND_DL'
$manifestArguments = @{
    Engine = 'whisper.cpp'
    SourceRoot = $sourcePath
    BuildDirectory = $buildPath
    CudaArchitectures = $architectures
    Executable = $executable
    RuntimeRoot = $runtimePath
    MinimumRuntimeVersion = $MinimumRuntimeVersion
    RuntimeDlls = $RuntimeDlls
    DynamicDlls = $DynamicDlls
}
if ($backendDl -in @('ON', '1', 'TRUE')) {
    if (-not (Test-Path -LiteralPath $plugin -PathType Leaf)) {
        throw "GGML_BACKEND_DL is enabled but ggml-cuda.dll is missing beside the executable: $plugin"
    }
    $manifestArguments.Plugin = $plugin
}
elseif (Test-Path -LiteralPath $plugin) {
    throw 'The CMake cache selects a static CUDA backend but ggml-cuda.dll exists beside the executable.'
}

& (Join-Path $PSScriptRoot '..\Tools\WriteCudaBackendManifest.ps1') @manifestArguments
if (-not (Test-Path -LiteralPath $manifestPath -PathType Leaf)) {
    throw 'The classic whisper.cpp manifest writer returned without publishing cuda-backend.manifest.'
}
Write-Host "Built and authenticated pinned classic whisper.cpp CUDA engine: $executable"
Write-Host "CUDA backend manifest: $manifestPath"
