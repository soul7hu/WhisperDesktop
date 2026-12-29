[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string]$NativeRoot,
    [Parameter(Mandatory = $true)]
    [ValidateNotNullOrEmpty()]
    [string]$RuntimeRoot
)

$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot 'CudaRuntimeVersion.psm1') -Force
Import-Module (Join-Path $PSScriptRoot 'CudaNativeBundleContract.psm1') -Force

$nativePath = (Resolve-Path -LiteralPath $NativeRoot).Path.TrimEnd('\')
$runtimePath = (Resolve-Path -LiteralPath $RuntimeRoot).Path.TrimEnd('\')
foreach ($entry in @(@($nativePath, 'native engine'), @($runtimePath, 'CUDA runtime'))) {
    $item = Get-Item -LiteralPath $entry[0] -Force
    if (-not $item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw "The selected $($entry[1]) root must be a regular directory, not a reparse point: $($entry[0])"
    }
}

$expectedNativeHashes = @{
    'transcribe.dll' = 'd9234957f00818c099453f0eb900de385fd12a236349ec602755703cbc82c50a'
    'ggml.dll' = '83dd7e54f74daba793064e72e16773006fc6cdd06cdf65b722e92b5eac4b5583'
    'ggml-base.dll' = 'd8f06a0a82bd0f899d42876c54aca52e1d794bb22bea2850e9d571c275313889'
    'ggml-cpu.dll' = 'a0fabf134cb7d755534ae552f8cebd113c0f7a2947d8e5721e43db0b74eea09f'
    'ggml-cuda.dll' = 'e2ec487def48f15f1993c8a562efdf588455f7f66a118538859949b5e0ef866b'
}
Assert-CudaNativeBundleDllSet -Root $nativePath -ExpectedDllNames @($expectedNativeHashes.Keys)
$nativeExports = @(Get-CudaPeExportNames -Path (Join-Path $nativePath 'transcribe.dll'))
$requiredExports = @('transcribe_version', 'transcribe_version_commit', 'transcribe_init_backends_default')
$missingExports = @($requiredExports | Where-Object { $nativeExports -notcontains $_ })
if ($nativeExports.Count -ne 171 -or $missingExports.Count -ne 0) {
    throw "The pinned native DLL export table is incomplete; found $($nativeExports.Count) named exports; missing: $($missingExports -join ', ')."
}
Write-Output ("TRANSCRIBE_NAMED_EXPORTS={0}" -f $nativeExports.Count)
foreach ($name in $expectedNativeHashes.Keys) {
    $path = Join-Path $nativePath $name
    if (-not (Test-CudaPe64File -Path $path)) { throw "Native engine component is not an x64 PE32+ image: $name" }
    $actualHash = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actualHash -cne $expectedNativeHashes[$name]) { throw "Native engine component differs from the pinned official v0.6.0 bundle: $name" }
}
$contractPath = Join-Path $nativePath 'contract.json'
$contract = Get-Content -LiteralPath $contractPath -Raw | ConvertFrom-Json
if ($contract.version -ne '0.6.0' -or $contract.header_hash -ne 'bbf5386cbd965136' -or
    $null -ne $contract.lane -or [string]::Join(',', @($contract.backends)) -cne 'cuda,vulkan,cpu') {
    throw 'The existing NativeRoot contract does not match the pinned transcribe.cpp v0.6.0 CUDA bundle.'
}

$runtimeInventory = @(Get-CudaRuntimeDllInventory -Root $runtimePath)
$requiredRuntimeNames = @('cudart64_12.dll', 'cublas64_12.dll', 'cublasLt64_12.dll')
$runtimeByName = [System.Collections.Generic.Dictionary[string,object]]::new([System.StringComparer]::OrdinalIgnoreCase)
foreach ($name in $requiredRuntimeNames) {
    $matches = @($runtimeInventory | Where-Object { $_.Name -ieq $name })
    if ($matches.Count -ne 1) { throw "Expected exactly one $name under RuntimeRoot; found $($matches.Count)." }
    if (-not (Test-CudaPe64File -Path $matches[0].FullName)) { throw "CUDA runtime DLL is not x64 PE32+: $name" }
    $version = Get-CudaRuntimeVersionFromFile -Path $matches[0].FullName
    if (-not (Test-CudaRuntimeVersionAtLeast -Actual $version -Required ([Version]'12.4'))) {
        throw "$name runtime $version is below the application minimum 12.4."
    }
    $runtimeByName.Add($name, $matches[0])
    Write-Output ("RUNTIME {0}: CUDA {1}; {2} bytes" -f $name, $version, $matches[0].Length)
}

# Resolve the existing native DLL import closure without loading unrelated DLLs.
$systemRoot = Join-Path $env:windir 'System32'
$queue = [System.Collections.Generic.Queue[string]]::new()
$visited = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$runtimeClosure = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$runtimeDirectories = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$systemDependencies = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
foreach ($name in $expectedNativeHashes.Keys) { $queue.Enqueue((Join-Path $nativePath $name)) }
while ($queue.Count -gt 0) {
    $imagePath = $queue.Dequeue()
    if (-not $visited.Add($imagePath)) { continue }
    foreach ($import in Get-CudaPeImports -Path $imagePath) {
        $name = [string]$import.Name
        if ($name -match '^(?i:api-ms-win-|ext-ms-win-)') { continue }
        if ($name -ieq 'nvcuda.dll') {
            $driverPath = Join-Path $systemRoot $name
            if (-not (Test-Path -LiteralPath $driverPath -PathType Leaf) -or
                -not (Test-CudaPe64File -Path $driverPath)) {
                throw 'The NVIDIA driver dependency nvcuda.dll is missing or not x64 in System32.'
            }
            $systemDependencies.Add($name) | Out-Null
            continue
        }
        $engineDependency = Join-Path $nativePath $name
        if (Test-Path -LiteralPath $engineDependency -PathType Leaf) {
            $engineItem = Get-Item -LiteralPath $engineDependency -Force
            if (($engineItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                throw "Native engine dependency is a reparse point: $name"
            }
            $queue.Enqueue($engineDependency)
            continue
        }
        $systemDependency = Join-Path $systemRoot $name
        if (Test-Path -LiteralPath $systemDependency -PathType Leaf) {
            $systemDependencies.Add($name) | Out-Null
            continue
        }
        $runtimeMatches = @($runtimeInventory | Where-Object { $_.Name -ieq $name })
        if ($runtimeMatches.Count -gt 1) { throw "Runtime dependency is ambiguous under RuntimeRoot: $name" }
        if ($runtimeMatches.Count -eq 1) {
            if (($runtimeMatches[0].Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                throw "CUDA runtime dependency is a reparse point: $name"
            }
            $runtimeClosure.Add($name) | Out-Null
            $runtimeDirectories.Add($runtimeMatches[0].DirectoryName) | Out-Null
            $queue.Enqueue($runtimeMatches[0].FullName)
            continue
        }
        throw "Unresolved native CUDA dependency '$name' imported by '$imagePath'."
    }
}
foreach ($name in $requiredRuntimeNames) {
    if (-not $runtimeClosure.Contains($name)) { throw "Expected CUDA runtime DLL is not part of the actual import closure: $name" }
}
if ($runtimeClosure.Count -ne $requiredRuntimeNames.Count) {
    throw "The native CUDA import closure requires an unexpected runtime DLL set: $(@($runtimeClosure | Sort-Object) -join ';')"
}
Write-Output ("NATIVE_DLLS_SCANNED={0}" -f $visited.Count)
Write-Output ("CUDA_RUNTIME_CLOSURE={0}" -f (@($runtimeClosure | Sort-Object) -join ';'))
Write-Output ("SYSTEM_DEPENDENCIES={0}" -f (@($systemDependencies | Sort-Object) -join ';'))

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class TranscribeCudaRuntimeProbe {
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
$loaded = [IntPtr]::Zero
try {
    $env:PATH = (@($nativePath) + @($runtimeDirectories) + @($oldPath)) -join ';'
    [void][TranscribeCudaRuntimeProbe]::SetDllDirectoryW($nativePath)
    $loaded = [TranscribeCudaRuntimeProbe]::LoadLibraryW((Join-Path $nativePath 'transcribe.dll'))
    if ($loaded -eq [IntPtr]::Zero) {
        throw "Could not load the pinned transcribe.dll with the selected runtime closure: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())"
    }
    foreach ($name in @('transcribe_version', 'transcribe_version_commit')) {
        $proc = [TranscribeCudaRuntimeProbe]::GetProcAddress($loaded, $name)
        if ($proc -eq [IntPtr]::Zero) { throw "The native transcribe.dll is missing required export $name." }
        $delegate = [Runtime.InteropServices.Marshal]::GetDelegateForFunctionPointer($proc, [TranscribeCudaRuntimeProbe+GetString])
        $value = [Runtime.InteropServices.Marshal]::PtrToStringAnsi($delegate.Invoke())
        Write-Output ("{0}={1}" -f $name, $value)
        if ($name -eq 'transcribe_version' -and $value -ne '0.6.0') { throw "Unexpected native transcribe version: $value" }
        if ($name -eq 'transcribe_version_commit' -and -not 'fcdf11ce393741db1bf7a84c9d3b6d74c6684866'.StartsWith($value, [StringComparison]::OrdinalIgnoreCase)) {
            throw "Unexpected native transcribe source commit: $value"
        }
    }
    $initProc = [TranscribeCudaRuntimeProbe]::GetProcAddress($loaded, 'transcribe_init_backends_default')
    $countProc = [TranscribeCudaRuntimeProbe]::GetProcAddress($loaded, 'transcribe_device_count')
    if ($initProc -eq [IntPtr]::Zero -or $countProc -eq [IntPtr]::Zero) {
        throw 'The native transcribe.dll is missing CUDA initialization/device-count exports.'
    }
    $init = [Runtime.InteropServices.Marshal]::GetDelegateForFunctionPointer($initProc, [TranscribeCudaRuntimeProbe+InitBackends])
    $count = [Runtime.InteropServices.Marshal]::GetDelegateForFunctionPointer($countProc, [TranscribeCudaRuntimeProbe+DeviceCount])
    $initResult = $init.Invoke()
    $deviceCount = $count.Invoke()
    Write-Output ("CUDA_BACKEND_INIT_RESULT={0}" -f $initResult)
    Write-Output ("TRANSCRIBE_DEVICE_COUNT={0}" -f $deviceCount)
    if ($initResult -ne 0 -or $deviceCount -lt 2) {
        throw 'The existing transcribe.cpp bundle did not initialize CPU plus at least one CUDA device.'
    }
}
finally {
    if ($loaded -ne [IntPtr]::Zero) { [void][TranscribeCudaRuntimeProbe]::FreeLibrary($loaded) }
    [void][TranscribeCudaRuntimeProbe]::SetDllDirectoryW($null)
    $env:PATH = $oldPath
}

Write-Output 'PASS: the existing transcribe.cpp CUDA native bundle initialized against the selected runtime.'
Write-Output 'NOTE: this test validates backend initialization/device enumeration, not transcription inference.'
