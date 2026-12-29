$ErrorActionPreference = 'Stop'
Import-Module (Join-Path $PSScriptRoot 'CudaNativeBundleContract.psm1') -Force

$testRoot = Join-Path ([IO.Path]::GetTempPath()) ("WhisperDesktop-CudaNativeSet-" + [Guid]::NewGuid().ToString('N'))
$expected = @('transcribe.dll', 'ggml.dll', 'ggml-base.dll', 'ggml-cpu.dll', 'ggml-cuda.dll')
function Assert-Throws {
    param([scriptblock] $Action, [string] $Message)
    $threw = $false
    try { & $Action } catch { $threw = $true }
    if (-not $threw) { throw $Message }
}

try {
    New-Item -ItemType Directory -Path $testRoot | Out-Null
    foreach ($name in $expected) {
        [IO.File]::WriteAllBytes((Join-Path $testRoot $name), [byte[]]@(0x4D, 0x5A))
    }
    Assert-CudaNativeBundleDllSet -Root $testRoot -ExpectedDllNames $expected
    Write-Host 'PASS: exact approved CUDA DLL set is accepted.'

    [IO.File]::WriteAllBytes((Join-Path $testRoot 'helper.dll'), [byte[]]@(0x4D, 0x5A))
    Assert-Throws { Assert-CudaNativeBundleDllSet -Root $testRoot -ExpectedDllNames $expected } 'Unexpected root-level helper.dll was accepted.'
    Remove-Item -LiteralPath (Join-Path $testRoot 'helper.dll') -Force
    Write-Host 'PASS: unexpected root-level DLL is rejected.'

    $nested = Join-Path $testRoot 'nested'
    New-Item -ItemType Directory -Path $nested | Out-Null
    [IO.File]::WriteAllBytes((Join-Path $nested 'ggml-vulkan.dll'), [byte[]]@(0x4D, 0x5A))
    Assert-Throws { Assert-CudaNativeBundleDllSet -Root $testRoot -ExpectedDllNames $expected } 'Nested ggml-vulkan.dll was accepted.'
    Remove-Item -LiteralPath $nested -Recurse -Force
    Write-Host 'PASS: nested backend DLL is rejected.'

    Remove-Item -LiteralPath (Join-Path $testRoot 'ggml-cuda.dll') -Force
    Assert-Throws { Assert-CudaNativeBundleDllSet -Root $testRoot -ExpectedDllNames $expected } 'Missing required ggml-cuda.dll was accepted.'
    Write-Host 'PASS: missing required DLL is rejected.'
}
finally {
    if (Test-Path -LiteralPath $testRoot) { Remove-Item -LiteralPath $testRoot -Recurse -Force }
}
