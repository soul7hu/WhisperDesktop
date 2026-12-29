Set-StrictMode -Version Latest

function Assert-CudaNativeBundleDllSet {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)]
        [string] $Root,

        [Parameter(Mandatory = $true)]
        [ValidateNotNullOrEmpty()]
        [string[]] $ExpectedDllNames
    )

    $rootPath = (Resolve-Path -LiteralPath $Root -ErrorAction Stop).Path
    $rootItem = Get-Item -LiteralPath $rootPath -Force -ErrorAction Stop
    if (-not $rootItem.PSIsContainer -or
        ($rootItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw "CUDA native bundle root must be a regular directory: $rootPath"
    }

    $expected = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($name in $ExpectedDllNames) {
        if ([string]::IsNullOrWhiteSpace($name) -or
            [IO.Path]::GetFileName($name) -cne $name -or
            [IO.Path]::GetExtension($name) -ine '.dll') {
            throw "Expected CUDA native DLL entry is not a plain DLL basename: '$name'"
        }
        if (-not $expected.Add($name)) {
            throw "Duplicate expected CUDA native DLL basename: $name"
        }
    }

    $pending = [System.Collections.Generic.Stack[string]]::new()
    $pending.Push($rootPath)
    $found = [System.Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    while ($pending.Count -gt 0) {
        $directory = $pending.Pop()
        foreach ($entry in [IO.Directory]::EnumerateFileSystemEntries($directory)) {
            $attributes = [IO.File]::GetAttributes($entry)
            if (($attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                throw "CUDA native bundle contains a reparse point: $entry"
            }
            if (($attributes -band [IO.FileAttributes]::Directory) -ne 0) {
                $pending.Push($entry)
                continue
            }
            if ([IO.Path]::GetExtension($entry) -ine '.dll') { continue }

            $name = [IO.Path]::GetFileName($entry)
            if (-not [string]::Equals([IO.Path]::GetDirectoryName($entry), $rootPath, [StringComparison]::OrdinalIgnoreCase)) {
                throw "CUDA native bundle DLLs must be direct children of NativeRoot; nested DLL found: $entry"
            }
            if (-not $expected.Contains($name)) {
                throw "CUDA native bundle contains an unapproved DLL: $name"
            }
            if (-not $found.Add($name)) {
                throw "CUDA native bundle contains a duplicate DLL basename: $name"
            }
            [void]$expected.Remove($name)
        }
    }

    if ($expected.Count -ne 0) {
        throw "CUDA native bundle is missing required DLL(s): $([string]::Join(', ', @($expected | Sort-Object)))"
    }
}

Export-ModuleMember -Function Assert-CudaNativeBundleDllSet
