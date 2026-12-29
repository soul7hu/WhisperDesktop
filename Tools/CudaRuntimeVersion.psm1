Set-StrictMode -Version Latest

function ConvertTo-CudaRuntimeVersion {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)]
        [ValidateNotNullOrEmpty()]
        [string] $VersionText
    )

    $normalized = $VersionText.Trim().Replace(',', '.')
    $parts = @($normalized -split '\.')
    if ($parts.Count -ge 4 -and $parts[0] -match '^\d+$' -and [int]$parts[0] -lt 10) {
        # NVIDIA's Windows VERSIONINFO commonly reports 6.14.11.12040 for
        # CUDA 12.4.0 (cudart), or 6.14.11.1245 for CUDA 12.4.5 (cuBLAS).
        # The CUDA release is encoded in the product-private/revision part,
        # not in the leading 6.14 Windows resource version.
        $encoded = 0
        if (-not [int]::TryParse($parts[$parts.Count - 1], [ref]$encoded)) {
            throw "NVIDIA CUDA DLL version has an invalid encoded release: $VersionText"
        }

        if ($encoded -ge 10000) {
            $major = [int][math]::Floor($encoded / 1000)
            $minor = [int][math]::Floor(($encoded % 1000) / 10)
            $patch = $encoded % 10
        }
        elseif ($encoded -ge 1000) {
            $major = [int][math]::Floor($encoded / 100)
            $minor = [int][math]::Floor(($encoded % 100) / 10)
            $patch = $encoded % 10
        }
        else {
            throw "NVIDIA CUDA DLL version does not contain a supported CUDA release encoding: $VersionText"
        }

        if ($major -lt 10 -or $minor -lt 0 -or $minor -gt 99) {
            throw "NVIDIA CUDA DLL version decoded to an invalid release: $VersionText"
        }
        return [Version]::new($major, $minor, $patch)
    }

    $version = [Version]::Parse($normalized)
    if ($version.Major -lt 10) {
        throw "CUDA DLL version is not a CUDA toolkit/runtime version: $VersionText"
    }
    return $version
}

function Test-CudaSafeDllName([string] $Name) {
    if ([string]::IsNullOrWhiteSpace($Name) -or $Name.Length -le 4 -or $Name.Length -gt 260) { return $false }
    if ($Name -notmatch '^[\x20-\x7E]+$' -or $Name -match '[\\/:;]' -or $Name -in @('.', '..')) { return $false }
    return ($Name -match '(?i)\.dll$')
}

function Get-CudaRuntimeVersionFromFile {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)]
        [ValidateNotNullOrEmpty()]
        [string] $Path
    )

    $info = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($Path)
    foreach ($candidate in @($info.ProductVersion, $info.FileVersion)) {
        if ([string]::IsNullOrWhiteSpace($candidate)) { continue }
        try {
            return ConvertTo-CudaRuntimeVersion -VersionText $candidate
        }
        catch {
            # Try the other VERSIONINFO string before failing closed.
        }
    }
    throw "The CUDA DLL has no decodable CUDA runtime version resource: $Path"
}

function Test-CudaRuntimeVersionAtLeast {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)] [Version] $Actual,
        [Parameter(Mandatory = $true)] [Version] $Required
    )

    # CUDA runtime compatibility is a major/minor contract. Patch/build
    # components in NVIDIA's DLL resources differ between cudart and cuBLAS.
    return ($Actual.Major -gt $Required.Major) -or
        ($Actual.Major -eq $Required.Major -and $Actual.Minor -ge $Required.Minor)
}

function Get-CudaRuntimeDllInventory {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)]
        [ValidateNotNullOrEmpty()]
        [string] $Root
    )

    $rootPath = [IO.Path]::GetFullPath($Root)
    $rootItem = Get-Item -LiteralPath $rootPath -Force -ErrorAction Stop
    if (-not $rootItem.PSIsContainer -or
        ($rootItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw 'The selected CUDA runtime root must be an existing regular directory, not a reparse point.'
    }

    # Match CudaRuntimeResolver::selectRuntimeDirectory: prefer direct DLLs;
    # otherwise use the conventional Toolkit bin folder when present.
    $scanRoot = $rootPath
    $directDlls = @(Get-ChildItem -LiteralPath $rootPath -Filter '*.dll' -File -Force -ErrorAction Stop |
        Where-Object { ($_.Attributes -band [IO.FileAttributes]::ReparsePoint) -eq 0 })
    if ($directDlls.Count -eq 0) {
        $toolkitBin = Join-Path $rootPath 'bin'
        if (Test-Path -LiteralPath $toolkitBin -PathType Container) {
            $binItem = Get-Item -LiteralPath $toolkitBin -Force -ErrorAction Stop
            if (($binItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                throw 'The selected CUDA Toolkit bin directory is a reparse point and cannot be scanned safely.'
            }
            $scanRoot = $toolkitBin
        }
    }

    $pending = [System.Collections.Generic.Stack[object]]::new()
    $pending.Push([pscustomobject]@{ Path = $scanRoot; Depth = 0 })
    $files = [System.Collections.Generic.List[object]]::new()
    $fileCount = 0
    while ($pending.Count -gt 0) {
        $directory = $pending.Pop()
        if ($directory.Depth -gt 10) {
            throw 'The selected CUDA runtime folder exceeds the safe recursion depth limit (10).'
        }
        $entries = Get-ChildItem -LiteralPath $directory.Path -Force -ErrorAction Stop
        foreach ($entry in $entries) {
            # Never follow junctions/symlinks. The native resolver applies the
            # same rule and scans only ordinary directories/files.
            if (($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) { continue }
            if ($entry.PSIsContainer) {
                if ($entry.Name -ieq '.whisperdesktop-runtime-stage') { continue }
                if (($directory.Depth + 1) -gt 10) {
                    throw 'The selected CUDA runtime folder exceeds the safe recursion depth limit (10).'
                }
                $pending.Push([pscustomobject]@{ Path = $entry.FullName; Depth = $directory.Depth + 1 })
                continue
            }
            $fileCount++
            if ($fileCount -gt 32768) {
                throw 'The selected CUDA runtime folder exceeds the safe file-count limit (32768).'
            }
            if ($entry.Extension -ieq '.dll') { $files.Add($entry) }
        }
    }
    return $files.ToArray()
}

function Test-CudaPe64File {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)]
        [ValidateNotNullOrEmpty()]
        [string] $Path
    )

    $stream = $null
    $reader = $null
    try {
        $stream = [System.IO.File]::Open($Path, [System.IO.FileMode]::Open,
            [System.IO.FileAccess]::Read, [System.IO.FileShare]::Read)
        if ($stream.Length -lt 256) { return $false }
        $reader = [System.IO.BinaryReader]::new($stream)
        if ($reader.ReadUInt16() -ne 0x5A4D) { return $false }
        $stream.Position = 0x3c
        $peOffset = $reader.ReadInt32()
        if ($peOffset -lt 64 -or $peOffset -gt ($stream.Length - 26)) { return $false }
        $stream.Position = $peOffset
        if ($reader.ReadUInt32() -ne 0x00004550) { return $false }
        $machine = $reader.ReadUInt16()
        $stream.Position = $peOffset + 24
        $optionalMagic = $reader.ReadUInt16()
        return ($machine -eq 0x8664) -and ($optionalMagic -eq 0x20b)
    }
    catch {
        return $false
    }
    finally {
        if ($reader) { $reader.Dispose() }
        elseif ($stream) { $stream.Dispose() }
    }
}

function Get-CudaPeImports {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)]
        [ValidateNotNullOrEmpty()]
        [string] $Path
    )

    if (-not (Test-CudaPe64File -Path $Path)) {
        throw "The PE import scanner requires a valid x64 PE32+ image: $Path"
    }
    $stream = $null
    $reader = $null
    try {
        $stream = [System.IO.File]::Open($Path, [System.IO.FileMode]::Open,
            [System.IO.FileAccess]::Read, [System.IO.FileShare]::Read)
        $reader = [System.IO.BinaryReader]::new($stream)
        $stream.Position = 0x3c
        $peOffset = $reader.ReadInt32()
        $stream.Position = $peOffset + 6
        $sectionCount = $reader.ReadUInt16()
        $stream.Position = $peOffset + 20
        $optionalSize = $reader.ReadUInt16()
        if ($sectionCount -lt 1 -or $sectionCount -gt 96 -or $optionalSize -lt 224) {
            throw "The PE optional header or section table is incomplete: $Path"
        }

        $optionalStart = [long]$peOffset + 24
        $stream.Position = $optionalStart
        if ($reader.ReadUInt16() -ne 0x20b) { throw "The PE image is not PE32+: $Path" }
        $stream.Position = $optionalStart + 24
        $imageBase = $reader.ReadUInt64()
        $stream.Position = $optionalStart + 60
        $sizeOfHeaders = $reader.ReadUInt32()
        $stream.Position = $optionalStart + 108
        $directoryCount = $reader.ReadUInt32()
        if ($directoryCount -lt 2) { throw "The PE image has no import directory: $Path" }
        $stream.Position = $optionalStart + 112 + 8
        $importRva = $reader.ReadUInt32()
        $importSize = $reader.ReadUInt32()
        $delayRva = [uint32]0
        $delaySize = [uint32]0
        if ($directoryCount -ge 14 -and $optionalSize -ge (112 + (14 * 8))) {
            $stream.Position = $optionalStart + 112 + (13 * 8)
            $delayRva = $reader.ReadUInt32()
            $delaySize = $reader.ReadUInt32()
        }

        $sections = New-Object System.Collections.Generic.List[object]
        $sectionStart = $optionalStart + $optionalSize
        $stream.Position = $sectionStart
        for ($i = 0; $i -lt $sectionCount; $i++) {
            $null = $reader.ReadBytes(8)
            $virtualSize = $reader.ReadUInt32()
            $virtualAddress = $reader.ReadUInt32()
            $rawSize = $reader.ReadUInt32()
            $rawPointer = $reader.ReadUInt32()
            $null = $reader.ReadBytes(16)
            $sections.Add([pscustomobject]@{
                VirtualSize = [long]$virtualSize
                VirtualAddress = [long]$virtualAddress
                RawSize = [long]$rawSize
                RawPointer = [long]$rawPointer
            })
        }

        $rvaToRange = {
            param([uint32] $Rva)
            if ([long]$Rva -lt [long]$sizeOfHeaders) {
                if ([long]$Rva -ge $stream.Length) { throw "PE header RVA is outside the file: $Path" }
                $available = [Math]::Min([long]$sizeOfHeaders - [long]$Rva, $stream.Length - [long]$Rva)
                return [pscustomobject]@{ Offset = [long]$Rva; Available = [long]$available }
            }
            foreach ($section in $sections) {
                $start = [long]$section.VirtualAddress
                $span = [Math]::Max([long]$section.VirtualSize, [long]$section.RawSize)
                if ([long]$Rva -ge $start -and [long]$Rva -lt ($start + $span)) {
                    $delta = [long]$Rva - $start
                    if ($delta -ge [long]$section.RawSize) { throw "PE RVA points into an unbacked virtual section: $Path" }
                    $offset = [long]$section.RawPointer + $delta
                    if ($offset -ge $stream.Length) { throw "PE RVA resolves beyond the file: $Path" }
                    $available = [Math]::Min([long]$section.RawSize - $delta, $stream.Length - $offset)
                    return [pscustomobject]@{ Offset = [long]$offset; Available = [long]$available }
                }
            }
            throw "PE RVA cannot be mapped to a file offset: $Path"
        }
        $rvaToOffset = {
            param([uint32] $Rva, [long] $RequiredBytes = 1)
            if ($RequiredBytes -le 0) { throw "PE RVA range length must be positive: $Path" }
            $range = & $rvaToRange $Rva
            if ($RequiredBytes -gt [long]$range.Available) {
                throw "PE RVA range exceeds backed section/file bytes: $Path"
            }
            return [long]$range.Offset
        }
        $readAsciiZ = {
            param([uint32] $Rva)
            $range = & $rvaToRange $Rva
            $offset = [long]$range.Offset
            $maxLength = [int][Math]::Min(260, [long]$range.Available)
            $stream.Position = [long]$offset
            $bytes = New-Object System.Collections.Generic.List[byte]
            $terminated = $false
            for ($n = 0; $n -lt $maxLength; $n++) {
                $byte = $reader.ReadByte()
                if ($byte -eq 0) { $terminated = $true; break }
                if ($byte -lt 0x20 -or $byte -gt 0x7e) { throw "PE import DLL name contains a non-printable or non-ASCII byte: $Path" }
                $bytes.Add($byte)
            }
            if (-not $terminated -or $bytes.Count -eq 0) { throw "PE import DLL name is unterminated or empty: $Path" }
            $name = [System.Text.Encoding]::ASCII.GetString($bytes.ToArray())
            if (-not (Test-CudaSafeDllName $name)) {
                throw "PE import DLL name is unsafe or is not a DLL basename: $Path"
            }
            return $name
        }

        $imports = New-Object System.Collections.Generic.List[object]
        if (($importRva -eq 0) -ne ($importSize -eq 0)) {
            throw "PE import directory has an inconsistent RVA/size pair: $Path"
        }
        if ($importRva -ne 0 -and $importSize -ne 0) {
            if ([long]$importSize -gt (16 * 1024 * 1024)) {
                throw "PE import directory exceeds the 16 MiB inspection limit: $Path"
            }
            $descriptorOffset = & $rvaToOffset $importRva ([long]$importSize)
            $descriptorCount = [int][Math]::Min([Math]::Floor($importSize / 20), 4096)
            $terminated = $false
            for ($i = 0; $i -lt $descriptorCount; $i++) {
                $stream.Position = [long]$descriptorOffset + ($i * 20)
                $values = @($reader.ReadUInt32(), $reader.ReadUInt32(), $reader.ReadUInt32(), $reader.ReadUInt32(), $reader.ReadUInt32())
                if (@($values | Where-Object { $_ -ne 0 }).Count -eq 0) { $terminated = $true; break }
                if ($values[3] -eq 0) { throw "PE import descriptor has no DLL name RVA: $Path" }
                $imports.Add([pscustomobject]@{ Name = (& $readAsciiZ ([uint32]$values[3])); Kind = 'static' })
            }
            if (-not $terminated) { throw "PE import descriptor table is not terminated within its declared size: $Path" }
        }

        if (($delayRva -eq 0) -ne ($delaySize -eq 0)) {
            throw "PE delay-import directory has an inconsistent RVA/size pair: $Path"
        }
        if ($delayRva -ne 0 -and $delaySize -ne 0) {
            if ([long]$delaySize -gt (16 * 1024 * 1024)) {
                throw "PE delay-import directory exceeds the 16 MiB inspection limit: $Path"
            }
            $descriptorOffset = & $rvaToOffset $delayRva ([long]$delaySize)
            $descriptorCount = [int][Math]::Min([Math]::Floor($delaySize / 32), 4096)
            $terminated = $false
            for ($i = 0; $i -lt $descriptorCount; $i++) {
                $stream.Position = [long]$descriptorOffset + ($i * 32)
                $values = @($reader.ReadUInt32(), $reader.ReadUInt32(), $reader.ReadUInt32(), $reader.ReadUInt32(),
                    $reader.ReadUInt32(), $reader.ReadUInt32(), $reader.ReadUInt32(), $reader.ReadUInt32())
                if (@($values | Where-Object { $_ -ne 0 }).Count -eq 0) { $terminated = $true; break }
                if ($values[1] -eq 0) { throw "PE delay-import descriptor has no DLL name: $Path" }
                if (($values[0] -band 1) -ne 0) { $nameRva = [uint32]$values[1] }
                else {
                    if ([uint64]$values[1] -lt $imageBase) { throw "PE delay-import VA precedes ImageBase: $Path" }
                    $nameDelta = [uint64]$values[1] - $imageBase
                    if ($nameDelta -gt [uint32]::MaxValue) { throw "PE delay-import name RVA is out of range: $Path" }
                    $nameRva = [uint32]$nameDelta
                }
                $imports.Add([pscustomobject]@{ Name = (& $readAsciiZ $nameRva); Kind = 'delay' })
            }
            if (-not $terminated) { throw "PE delay-import descriptor table is not terminated within its declared size: $Path" }
        }
        return $imports.ToArray()
    }
    finally {
        if ($reader) { $reader.Dispose() }
        elseif ($stream) { $stream.Dispose() }
    }
}

function Get-CudaPeExportNames {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory = $true)]
        [ValidateNotNullOrEmpty()]
        [string] $Path
    )

    if (-not (Test-CudaPe64File -Path $Path)) {
        throw "The PE export scanner requires a valid x64 PE32+ image: $Path"
    }
    $stream = $null
    $reader = $null
    try {
        $stream = [System.IO.File]::Open($Path, [System.IO.FileMode]::Open,
            [System.IO.FileAccess]::Read, [System.IO.FileShare]::Read)
        $reader = [System.IO.BinaryReader]::new($stream)
        $stream.Position = 0x3c
        $peOffset = $reader.ReadInt32()
        $stream.Position = $peOffset + 6
        $sectionCount = $reader.ReadUInt16()
        $stream.Position = $peOffset + 20
        $optionalSize = $reader.ReadUInt16()
        if ($sectionCount -lt 1 -or $sectionCount -gt 96 -or $optionalSize -lt 240) {
            throw "The PE optional header or section table is incomplete: $Path"
        }

        $optionalStart = [long]$peOffset + 24
        $stream.Position = $optionalStart + 60
        $sizeOfHeaders = [long]$reader.ReadUInt32()
        $stream.Position = $optionalStart + 108
        $directoryCount = $reader.ReadUInt32()
        if ($directoryCount -lt 1) { throw "The PE image has no export directory: $Path" }
        $stream.Position = $optionalStart + 112
        $exportRva = $reader.ReadUInt32()
        $exportSize = $reader.ReadUInt32()
        if ($exportRva -eq 0 -or $exportSize -lt 40 -or $exportSize -gt (16 * 1024 * 1024)) {
            throw "The PE export directory is absent or outside the inspection size limit: $Path"
        }

        $sections = [System.Collections.Generic.List[object]]::new()
        $stream.Position = $optionalStart + $optionalSize
        for ($i = 0; $i -lt $sectionCount; $i++) {
            $null = $reader.ReadBytes(8)
            $virtualSize = $reader.ReadUInt32()
            $virtualAddress = $reader.ReadUInt32()
            $rawSize = $reader.ReadUInt32()
            $rawPointer = $reader.ReadUInt32()
            $null = $reader.ReadBytes(16)
            $sections.Add([pscustomobject]@{
                VirtualSize = [long]$virtualSize
                VirtualAddress = [long]$virtualAddress
                RawSize = [long]$rawSize
                RawPointer = [long]$rawPointer
            })
        }
        $rvaToOffset = {
            param([uint32] $Rva, [long] $RequiredBytes = 1)
            if ([long]$Rva -lt $sizeOfHeaders) {
                $offset = [long]$Rva
                $available = [Math]::Min($sizeOfHeaders - $offset, $stream.Length - $offset)
            }
            else {
                $found = $false
                foreach ($section in $sections) {
                    $start = [long]$section.VirtualAddress
                    $span = [Math]::Max([long]$section.VirtualSize, [long]$section.RawSize)
                    if ([long]$Rva -ge $start -and [long]$Rva -lt ($start + $span)) {
                        $delta = [long]$Rva - $start
                        if ($delta -ge [long]$section.RawSize) { throw "PE export RVA points into an unbacked section: $Path" }
                        $offset = [long]$section.RawPointer + $delta
                        $available = [Math]::Min([long]$section.RawSize - $delta, $stream.Length - $offset)
                        $found = $true
                        break
                    }
                }
                if (-not $found) { throw "PE export RVA cannot be mapped to a file offset: $Path" }
            }
            if ($offset -lt 0 -or $offset -ge $stream.Length -or $RequiredBytes -le 0 -or $RequiredBytes -gt $available) {
                throw "PE export RVA range exceeds backed file bytes: $Path"
            }
            return [pscustomobject]@{ Offset = [long]$offset; Available = [long]$available }
        }

        $exportRange = & $rvaToOffset $exportRva 40
        $exportOffset = [long]$exportRange.Offset
        $stream.Position = $exportOffset + 20
        $numberOfFunctions = $reader.ReadUInt32()
        $numberOfNames = $reader.ReadUInt32()
        $addressOfFunctions = $reader.ReadUInt32()
        $addressOfNames = $reader.ReadUInt32()
        $addressOfNameOrdinals = $reader.ReadUInt32()
        if ($numberOfFunctions -eq 0 -or $numberOfNames -eq 0 -or
            $numberOfNames -gt $numberOfFunctions -or $numberOfNames -gt 65536 -or
            $addressOfFunctions -eq 0 -or $addressOfNames -eq 0 -or $addressOfNameOrdinals -eq 0) {
            throw "The PE export name table has invalid counts or pointers: $Path"
        }
        $namesOffset = (& $rvaToOffset $addressOfNames ([long]$numberOfNames * 4)).Offset
        $ordinalsOffset = (& $rvaToOffset $addressOfNameOrdinals ([long]$numberOfNames * 2)).Offset
        $null = & $rvaToOffset $addressOfFunctions ([long]$numberOfFunctions * 4)
        $names = [System.Collections.Generic.List[string]]::new()
        for ($i = 0; $i -lt $numberOfNames; $i++) {
            $stream.Position = $namesOffset + ([long]$i * 4)
            $nameRva = $reader.ReadUInt32()
            if ($nameRva -eq 0) { throw "The PE export name table contains a null entry: $Path" }
            $stream.Position = $ordinalsOffset + ([long]$i * 2)
            if ($reader.ReadUInt16() -ge $numberOfFunctions) { throw "The PE export name ordinal is outside the function table: $Path" }
            $nameRange = & $rvaToOffset $nameRva
            $nameOffset = [long]$nameRange.Offset
            $nameLengthLimit = [int][Math]::Min(512, [long]$nameRange.Available)
            $stream.Position = $nameOffset
            $bytes = [System.Collections.Generic.List[byte]]::new()
            $terminated = $false
            for ($n = 0; $n -lt $nameLengthLimit; $n++) {
                $byte = $reader.ReadByte()
                if ($byte -eq 0) { $terminated = $true; break }
                if ($byte -lt 0x21 -or $byte -gt 0x7e) { throw "PE export name contains a non-printable or non-ASCII byte: $Path" }
                $bytes.Add($byte)
            }
            if (-not $terminated -or $bytes.Count -eq 0) { throw "PE export name is empty or unterminated: $Path" }
            $names.Add([System.Text.Encoding]::ASCII.GetString($bytes.ToArray()))
        }
        return @($names | Sort-Object -Unique)
    }
    finally {
        if ($reader) { $reader.Dispose() }
        elseif ($stream) { $stream.Dispose() }
    }
}

Export-ModuleMember -Function ConvertTo-CudaRuntimeVersion, Test-CudaSafeDllName, Get-CudaRuntimeVersionFromFile, Test-CudaRuntimeVersionAtLeast, Get-CudaRuntimeDllInventory, Test-CudaPe64File, Get-CudaPeImports, Get-CudaPeExportNames
