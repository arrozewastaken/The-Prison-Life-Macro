param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$buildScript = Join-Path $PSScriptRoot "build.py"
$python = Get-Command py -ErrorAction SilentlyContinue

if ($python) {
    & $python.Source -3 $buildScript --config $Configuration
} else {
    $python = Get-Command python -ErrorAction SilentlyContinue
    if (-not $python) {
        throw "Python 3 was not found. Install Python 3 and CMake, then retry."
    }
    & $python.Source $buildScript --config $Configuration
}
if ($LASTEXITCODE -ne 0) {
    throw "The Windows build failed with exit code $LASTEXITCODE."
}

$version = (Get-Content -LiteralPath (Join-Path $root "version") -Raw).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+$') {
    throw "Invalid project version: $version"
}

$buildOutput = Join-Path $root "build\windows-local\$Configuration"
$executable = Join-Path $buildOutput "Spencer-Macro-Utilities.exe"
if (-not (Test-Path -LiteralPath $executable -PathType Leaf)) {
    throw "The build completed without producing $executable"
}

$packageName = "Spencer-Macro-Utilities-V$version-Windows.exe"
$outputDir = Join-Path $root "build\windows-local\package-output"
$stageRoot = Join-Path $root "build\windows-local\package-stage"
$stage = Join-Path $stageRoot "Spencer-Macro-Utilities"
$zipPath = Join-Path $outputDir "Spencer-Macro-Utilities-Windows.zip"

if (Test-Path -LiteralPath $stageRoot) {
    Remove-Item -LiteralPath $stageRoot -Recurse -Force
}
New-Item -ItemType Directory -Path $stage -Force | Out-Null
New-Item -ItemType Directory -Path $outputDir -Force | Out-Null

Copy-Item -LiteralPath $executable -Destination (Join-Path $stage $packageName)
Copy-Item -LiteralPath (Join-Path $root "ahk") -Destination (Join-Path $stage "ahk") -Recurse
foreach ($file in @("README.md", "LICENSE", "PRIVACY.md", "THIRD_PARTY_NOTICES.md")) {
    Copy-Item -LiteralPath (Join-Path $root $file) -Destination (Join-Path $stage $file)
}
Copy-Item -LiteralPath (Join-Path $buildOutput "licenses") -Destination (Join-Path $stage "licenses") -Recurse

$looseExecutable = Join-Path $outputDir $packageName
Copy-Item -LiteralPath $executable -Destination $looseExecutable -Force
$looseAhk = Join-Path $outputDir "ahk"
if (Test-Path -LiteralPath $looseAhk) {
    Remove-Item -LiteralPath $looseAhk -Recurse -Force
}
Copy-Item -LiteralPath (Join-Path $root "ahk") -Destination $looseAhk -Recurse
foreach ($file in @("README.md", "LICENSE", "PRIVACY.md", "THIRD_PARTY_NOTICES.md")) {
    Copy-Item -LiteralPath (Join-Path $root $file) -Destination (Join-Path $outputDir $file) -Force
}
$looseLicenses = Join-Path $outputDir "licenses"
if (Test-Path -LiteralPath $looseLicenses) {
    Remove-Item -LiteralPath $looseLicenses -Recurse -Force
}
Copy-Item -LiteralPath (Join-Path $buildOutput "licenses") -Destination $looseLicenses -Recurse

if (Test-Path -LiteralPath $zipPath) {
    Remove-Item -LiteralPath $zipPath -Force
}
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open($zipPath, [IO.Compression.ZipArchiveMode]::Create)
try {
    $stagePath = (Resolve-Path -LiteralPath $stageRoot).Path.TrimEnd('\', '/')
    foreach ($file in Get-ChildItem -LiteralPath $stagePath -File -Recurse) {
        $relativePath = $file.FullName.Substring($stagePath.Length).TrimStart('\', '/').Replace('\', '/')
        $entry = $archive.CreateEntry($relativePath, [IO.Compression.CompressionLevel]::Optimal)
        $sourceStream = [IO.File]::OpenRead($file.FullName)
        $entryStream = $entry.Open()
        try {
            $sourceStream.CopyTo($entryStream)
        } finally {
            $entryStream.Dispose()
            $sourceStream.Dispose()
        }
    }
} finally {
    $archive.Dispose()
}

$archive = [IO.Compression.ZipFile]::OpenRead($zipPath)
try {
    foreach ($entry in @(
        "Spencer-Macro-Utilities/$packageName",
        "Spencer-Macro-Utilities/ahk/PressureJump.ahk",
        "Spencer-Macro-Utilities/THIRD_PARTY_NOTICES.md"
    )) {
        if (-not $archive.GetEntry($entry)) {
            throw "The Windows ZIP is missing required entry: $entry"
        }
    }
} finally {
    $archive.Dispose()
}

Write-Host "Built executable: $looseExecutable"
Write-Host "Portable ZIP:    $zipPath"
