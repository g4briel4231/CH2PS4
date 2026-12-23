[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$DependencyDirectory,
    [string]$Destination,
    [string]$FrameworkVersion = "v4.8",
    [string]$SongMidi,
    [switch]$SkipReferenceComparison
)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

function Run-Native {
    param([string]$Exe, [string[]]$Arguments)
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Exe failed (exit $LASTEXITCODE)" }
}

function Hash([string]$Path) {
    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

$deps = (Resolve-Path -LiteralPath $DependencyDirectory).Path
# Initialize after parameter binding for Windows PowerShell 5.1.
if (-not $Destination) { $Destination = Join-Path $PSScriptRoot "rebuilt" }
$Destination = [IO.Path]::GetFullPath($Destination)
if (Test-Path -LiteralPath $Destination) {
    throw "Destination already exists: $Destination. Choose a new destination."
}
if ($SongMidi) { $SongMidi = (Resolve-Path -LiteralPath $SongMidi).Path }
if ($FrameworkVersion -notmatch '^v4\.[0-9]+(?:\.[0-9]+)?$') { throw "Select an installed .NET Framework 4.x developer/targeting pack." }

$refRoot = Join-Path ${env:ProgramFiles(x86)} "Reference Assemblies\Microsoft\Framework\.NETFramework"
if (-not (Test-Path -LiteralPath (Join-Path $refRoot "$FrameworkVersion\mscorlib.dll"))) {
    throw "Targeting pack $FrameworkVersion not found. Install its .NET Framework Developer Pack (or select an installed pack with -FrameworkVersion)."
}
$msbuildCommand = Get-Command MSBuild.exe -ErrorAction SilentlyContinue
if ($msbuildCommand) { $MSBuild = $msbuildCommand.Source }
else {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path -LiteralPath $vswhere)) { throw "Visual Studio Installer / vswhere not found." }
    $MSBuild = @(& $vswhere -latest -products "*" -requires Microsoft.Component.MSBuild -find "MSBuild\Current\Bin\MSBuild.exe") | Select-Object -First 1
    if (-not $MSBuild -or -not (Test-Path -LiteralPath $MSBuild)) { throw "Install Visual Studio MSBuild and the C#/.NET Framework build tools." }
}

# Known hashes from the CH2GP4 alpha.6 bundle and the supplied ForgeToolGUI ZIP.
# These inputs are provided by the user for private testing, never redistributed here.
$allowed = @{
    "DtxCS.dll" = @(
        "be38f147cbe9b08de3ef1e58a528fdec2aa96653856f3d374b208a878c138429",
        "ab976ed4858bce13e04e80dc837b47438e8ed7852f97309753e4449cd805d88c"
    )
    "GameArchives.dll" = @(
        "abb8fc9ee4d0f7c842e201b4a829b2167bb6816937746a3d43b7e56bde96fb00",
        "bc26652d3049b8896d096093abcc53484d368997796c7a6303927c0b69284f22"
    )
    "LibOrbisPkg.dll" = @(
        "3b734fb05122e6756f8bc012e0f79255692d303224578321f91d740e43f746c5",
        "2eb73384efaa23136c14670fa140292519683911a20d9f89498430345923a298"
    )
}
$reference = @{
    "MidiCS.dll" = "6fe95ca2f6aa87f2df39f24455649e963953257da02de2a5b732e70ed3c36756"
    "LibForge.dll" = "afcede3c75e1494b44b794dfb60cb5ee7eb7249c0119c0f76dc443a00cefae0b"
}
foreach ($name in ($allowed.Keys | Sort-Object)) {
    $p = Join-Path $deps $name
    if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { throw "Missing private dependency: $name" }
    $h = Hash $p
    if ($allowed[$name] -notcontains $h) { throw "Unknown $name hash: $h. Use a known core or the original ForgeToolGUI UTF-8 ZIP." }
    Write-Host "Verified $name : $h"
}
if (-not $SkipReferenceComparison) {
    foreach ($name in ($reference.Keys | Sort-Object)) {
        $p = Join-Path $deps $name
        if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { throw "Missing reference DLL: $name" }
        if ((Hash $p) -ne $reference[$name]) { throw "The old UTF-8 reference $name differs from the analyzed ZIP; comparison would be invalid." }
    }
}

$stage = Join-Path ([IO.Path]::GetTempPath()) ("CH2PS4-UTF8-" + [Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $stage | Out-Null
$success = $false
try {
    foreach ($folder in @("MidiCS", "LibForge", "tests")) {
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot $folder) -Destination $stage -Recurse
    }
    $private = Join-Path $stage "private"
    New-Item -ItemType Directory -Path $private | Out-Null
    foreach ($name in $allowed.Keys) { Copy-Item -LiteralPath (Join-Path $deps $name) -Destination $private }

    $common = @("/nologo", "/t:Rebuild", "/v:minimal", "/p:Configuration=Release", "/p:Platform=AnyCPU",
        "/p:TargetFrameworkVersion=$FrameworkVersion", "/p:LangVersion=latest",
        "/p:Deterministic=true", "/p:DebugType=None", "/p:DebugSymbols=false")
    Write-Host "Compiling MidiCS ($FrameworkVersion)..."
    Run-Native $MSBuild (@((Join-Path $stage "MidiCS\MidiCS.csproj")) + $common)
    $midiDll = Join-Path $stage "MidiCS\bin\Release\MidiCS.dll"
    if (-not (Test-Path -LiteralPath $midiDll -PathType Leaf)) { throw "MidiCS.dll not produced." }
    Copy-Item -LiteralPath $midiDll -Destination $private

    Write-Host "Compiling LibForge ($FrameworkVersion)..."
    Run-Native $MSBuild (@((Join-Path $stage "LibForge\LibForge\LibForge\LibForge.csproj")) + $common +
        @("/p:CH2PS4DependencyDirectory=$private"))
    $forgeDll = Join-Path $stage "LibForge\LibForge\LibForge\bin\Release\LibForge.dll"
    if (-not (Test-Path -LiteralPath $forgeDll -PathType Leaf)) { throw "LibForge.dll not produced." }
    Copy-Item -LiteralPath $forgeDll -Destination $private

    Write-Host "Compiling regression suite..."
    Run-Native $MSBuild (@((Join-Path $stage "tests\Utf8Regression.csproj")) + $common +
        @("/p:TestDependencyDirectory=$private"))
    $testExe = Join-Path $stage "tests\bin\Release\Utf8Regression.exe"
    if (-not (Test-Path -LiteralPath $testExe -PathType Leaf)) { throw "Regression executable not produced." }
    $newRun = Join-Path $stage "run-new"
    New-Item -ItemType Directory -Path $newRun | Out-Null
    Copy-Item -LiteralPath $testExe -Destination $newRun
    foreach ($name in (@($allowed.Keys) + @($reference.Keys))) { Copy-Item -LiteralPath (Join-Path $private $name) -Destination $newRun }

    $newResults = Join-Path $stage "new-results"
    $arguments = @($newResults)
    if ($SongMidi) { $arguments += $SongMidi }
    Write-Host "Testing rebuilt libraries..."
    Run-Native (Join-Path $newRun "Utf8Regression.exe") $arguments

    $comparison = "Skipped by explicit request; behavior/API comparison not established."
    if (-not $SkipReferenceComparison) {
        $oldRun = Join-Path $stage "run-reference"
        New-Item -ItemType Directory -Path $oldRun | Out-Null
        Copy-Item -LiteralPath $testExe -Destination $oldRun
        foreach ($name in (@($allowed.Keys) + @($reference.Keys))) { Copy-Item -LiteralPath (Join-Path $deps $name) -Destination $oldRun }
        $oldResults = Join-Path $stage "old-results"
        $arguments = @($oldResults)
        if ($SongMidi) { $arguments += $SongMidi }
        Write-Host "Testing archived reference libraries in a separate process..."
        Run-Native (Join-Path $oldRun "Utf8Regression.exe") $arguments

        $outputs = @("normalized.mid", "synthetic.rbmid", "synthetic-roundtrip.mid", "public-api.txt")
        if ($SongMidi) { $outputs += @("real.rbmid", "real-roundtrip.mid") }
        foreach ($name in $outputs) {
            $a = Join-Path $newResults $name
            $b = Join-Path $oldResults $name
            if ((Hash $a) -ne (Hash $b)) { throw "Reference comparison failed: $name. Do not replace the CH2PS4 DLLs yet." }
            Write-Host "Identical: $name"
        }
        $comparison = "Passed: " + ($outputs -join ", ")
    }

    # Do not publish either library before all requested checks complete.
    if (Test-Path -LiteralPath $Destination) { throw "Destination appeared during build." }
    New-Item -ItemType Directory -Path $Destination | Out-Null
    Copy-Item -LiteralPath $midiDll -Destination $Destination
    Copy-Item -LiteralPath $forgeDll -Destination $Destination
    $report = @("CH2PS4 UTF-8 libraries rebuild 1", "Target framework: $FrameworkVersion",
        "Synthetic regression: passed", "Reference comparison: $comparison",
        "Real chart comparison requested: $([bool]$SongMidi)", "No CH2PS4 installation was modified.")
    foreach ($name in @("MidiCS.dll", "LibForge.dll")) {
        $report += "$name SHA256: $(Hash (Join-Path $Destination $name))"
    }
    $report | Set-Content -LiteralPath (Join-Path $Destination "BUILD-VALIDATION.txt") -Encoding UTF8
    $report | Write-Host
    $success = $true
    Write-Host "Rebuilt libraries saved to: $Destination"
} finally {
    if ($success) {
        Remove-Item -LiteralPath $stage -Recurse -Force
    } else {
        Write-Warning "Build/test incomplete. Private work directory retained for troubleshooting: $stage"
    }
}
