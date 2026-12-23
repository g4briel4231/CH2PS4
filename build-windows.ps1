[CmdletBinding()]
param(
    [string]$VcpkgRoot = $env:VCPKG_ROOT,
    [string]$Generator,
    [string]$OfflineInstalledDir,
    [string]$Destination = (Join-Path (Split-Path -Parent $MyInvocation.MyCommand.Path) "dist\CH2PS4")
)
$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest
function Run-Native {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed (exit $LASTEXITCODE)" }
}
$Root = $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
$VsRoot = $null
$VsVersion = $null
if (Test-Path $vswhere) {
    $VsRoot = & $vswhere -latest -products "*" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $VsVersion = & $vswhere -latest -products "*" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion
}
if (-not $Generator) {
    if ($VsVersion -and ([version]$VsVersion).Major -eq 18) { $Generator = "Visual Studio 18 2026" }
    else { $Generator = "Visual Studio 17 2022" }
}
if (-not $VcpkgRoot -and $VsRoot) {
    $candidate = Join-Path $VsRoot "VC\vcpkg"
    if (Test-Path (Join-Path $candidate "scripts\buildsystems\vcpkg.cmake")) { $VcpkgRoot = $candidate }
}
if (-not $VcpkgRoot -or -not (Test-Path (Join-Path $VcpkgRoot "scripts\buildsystems\vcpkg.cmake"))) {
    throw "vcpkg toolchain not found. Install/bootstrap vcpkg and pass -VcpkgRoot C:\path\to\vcpkg."
}
$VcpkgRoot = (Resolve-Path $VcpkgRoot).Path
$env:VCPKG_ROOT = $VcpkgRoot
if (-not (Test-Path (Join-Path $VcpkgRoot "vcpkg.exe"))) { throw "Run bootstrap-vcpkg.bat inside $VcpkgRoot first." }
$cmakeCommand = Get-Command cmake.exe -ErrorAction SilentlyContinue
if ($cmakeCommand) { $Cmake = $cmakeCommand.Source }
elseif ($VsRoot -and (Test-Path (Join-Path $VsRoot "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"))) {
    $Cmake = Join-Path $VsRoot "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
} else { throw "CMake not found. Install CMake or the Visual Studio C++ CMake tools." }
$Ctest = Join-Path (Split-Path -Parent $Cmake) "ctest.exe"
if (-not (Test-Path $Ctest)) { throw "ctest.exe not found next to cmake.exe." }
$Destination = [System.IO.Path]::GetFullPath($Destination)
if (Test-Path $Destination) { throw "Destination already exists: $Destination. Choose a new destination." }
$Build = Join-Path $Root "build\windows-x64"
$Extra = @()
if ($OfflineInstalledDir) {
    $OfflineInstalledDir = (Resolve-Path -LiteralPath $OfflineInstalledDir).Path
    foreach ($header in @("x64-windows-static\include\archive.h", "x64-windows-static\include\openssl\crypto.h", "x64-windows-static\include\expat.h")) {
        if (-not (Test-Path -LiteralPath (Join-Path $OfflineInstalledDir $header))) { throw "Offline dependency missing: $header" }
    }
    $Build = Join-Path $Root "build\windows-x64-offline"
    $Installed = Join-Path $Build "vcpkg_installed"
    if (-not (Test-Path -LiteralPath $Installed)) {
        New-Item -ItemType Directory -Force -Path $Build | Out-Null
        Copy-Item -LiteralPath $OfflineInstalledDir -Destination $Installed -Recurse
    }
    foreach ($header in @("x64-windows-static\include\archive.h", "x64-windows-static\include\openssl\crypto.h", "x64-windows-static\include\expat.h")) {
        if (-not (Test-Path -LiteralPath (Join-Path $Installed $header))) { throw "Incomplete copied offline dependency tree: $Installed" }
    }
    $Extra = @("-DVCPKG_INSTALLED_DIR=$Installed", "-DVCPKG_MANIFEST_INSTALL=OFF")
}
$Toolchain = Join-Path $VcpkgRoot "scripts\buildsystems\vcpkg.cmake"
Run-Native $Cmake (@("-S", $Root, "-B", $Build, "-G", $Generator, "-A", "x64", "-DCMAKE_TOOLCHAIN_FILE=$Toolchain", "-DVCPKG_TARGET_TRIPLET=x64-windows-static", "-DBUILD_TESTING=ON") + $Extra)
Run-Native $Cmake @("--build", $Build, "--config", "Release", "--parallel")
Run-Native $Ctest @("--test-dir", $Build, "-C", "Release", "--output-on-failure")
$Parent = Split-Path -Parent $Destination
New-Item -ItemType Directory -Force -Path $Parent | Out-Null
$Stage = Join-Path $Parent (".ch2ps4-build-" + [Guid]::NewGuid().ToString("N"))
try {
    Run-Native $Cmake @("--install", $Build, "--config", "Release", "--prefix", $Stage)
    $Exe = Join-Path $Stage "CH2PS4.exe"
    $Gui = Join-Path $Stage "CH2PS4GUI.exe"
    if (-not (Test-Path -LiteralPath $Gui -PathType Leaf)) { throw "GUI executable missing from install" }
    if (-not (Test-Path -LiteralPath (Join-Path $Stage "CH2PS4.ini") -PathType Leaf)) { throw "INI missing from install" }
    Run-Native (Join-Path $Stage "core\CH2PS4Pkg.exe") @("--version")
    Run-Native $Exe @("--version")
    Run-Native $Exe @("doctor")
    # A virus scanner can briefly hold a handle after doctor has exited.
    for ($attempt = 1; $attempt -le 10; $attempt++) {
        if (Test-Path -LiteralPath $Destination) { throw "Destination appeared during build: $Destination" }
        try {
            [System.IO.Directory]::Move($Stage, $Destination)
            break
        } catch {
            if ($attempt -eq 10) { throw }
            Start-Sleep -Milliseconds 500
        }
    }
    Write-Host "Build installed: $Destination"
} catch {
    if (Test-Path -LiteralPath $Stage) {
        Write-Warning "Staging directory retained for diagnosis: $Stage"
    }
    throw
}
