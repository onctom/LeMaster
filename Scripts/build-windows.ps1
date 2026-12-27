<#
.SYNOPSIS
    Configures and builds LeMaster on Windows.

.DESCRIPTION
    Run from a Developer PowerShell for Visual Studio so that MSVC and Ninja
    are on PATH. If they are not on PATH, the script looks for Visual Studio
    (including Build Tools) with vswhere and enters its x64 developer shell
    automatically.

    Presets:
      windows-ninja      Ninja + MSVC, Release build (VST3 + Standalone + tests) [default]
      windows-ninja-dev  Ninja + MSVC, Debug build with preview tool and tests
      windows-vs2022     Visual Studio 17 2022 solution, Release build

.EXAMPLE
    .\Scripts\build-windows.ps1
    .\Scripts\build-windows.ps1 -Preset windows-ninja-dev
    .\Scripts\build-windows.ps1 -Preset windows-vs2022
    .\Scripts\build-windows.ps1 -Preset windows-ninja -JuceDir C:\JUCE
#>
param(
    [ValidateSet("windows-ninja", "windows-ninja-dev", "windows-vs2022")]
    [string]$Preset = "windows-ninja",

    [string]$JuceDir = $env:JUCE_DIR
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot

# Locate Visual Studio / Build Tools if the developer environment is not active.
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or
    -not (Get-Command cmake.exe -ErrorAction SilentlyContinue) -or
    -not (Get-Command ninja.exe -ErrorAction SilentlyContinue)) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vsPath = & $vswhere -latest -products * `
            -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
            -property installationPath

        if ($vsPath) {
            $vsNinja = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja"
            if (Test-Path $vsNinja) {
                $env:PATH = "$vsNinja;$env:PATH"
            }

            $vsCmake = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
            if (Test-Path $vsCmake) {
                $env:PATH = "$vsCmake;$env:PATH"
            }

            if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
                $devShell = Join-Path $vsPath "Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
                if (Test-Path $devShell) {
                    Import-Module $devShell
                    Enter-VsDevShell -VsInstallPath $vsPath -SkipAutomaticLocation -DevCmdArguments "-arch=x64"
                }
            }
        }
    }
}

if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    Write-Host ("ERROR: MSVC cl.exe was not found. Install Visual Studio 2022 (Community or Build Tools) " +
                "with the 'Desktop development with C++' workload, then run this script from a " +
                "Developer PowerShell for VS 2022.") -ForegroundColor Red
    exit 1
}

if (-not (Get-Command cmake.exe -ErrorAction SilentlyContinue)) {
    Write-Host "ERROR: CMake was not found. Install CMake 3.22 or newer and reopen your terminal." -ForegroundColor Red
    exit 1
}

if ($Preset -like "windows-ninja*" -and -not (Get-Command ninja.exe -ErrorAction SilentlyContinue)) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $msbuildPath = $null
    if (Test-Path $vswhere) {
        $msbuildPath = & $vswhere -latest -products * `
            -requires Microsoft.Component.MSBuild `
            -property installationPath
    }

    if ($msbuildPath) {
        Write-Host "==> Ninja was not found; falling back to the Visual Studio 17 2022 generator."
        $Preset = "windows-vs2022"
    } else {
        Write-Host ("ERROR: Ninja was not found. Install Ninja (winget install Ninja-build.Ninja) or use " +
                    "-Preset windows-vs2022 with a Visual Studio installation that includes MSBuild.") -ForegroundColor Red
        exit 1
    }
}

Set-Location $root

if ([string]::IsNullOrWhiteSpace($JuceDir) -and (Test-Path "$HOME\JUCE")) {
    $JuceDir = "$HOME\JUCE"
}

$env:JUCE_DIR = $JuceDir

Write-Host "==> Configuring preset '$Preset' (JUCE_DIR=$(if ($JuceDir) { $JuceDir } else { 'FetchContent' }))"
cmake --preset $Preset
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "==> Building"
if ($Preset -eq "windows-vs2022") {
    cmake --build --preset windows-vs2022 --config Release --parallel
} else {
    cmake --build --preset $Preset --parallel
}
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "==> Running tests"
ctest --preset $Preset --output-on-failure
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$binaryDir = switch ($Preset) {
    "windows-ninja" { "build\windows-ninja" }
    "windows-ninja-dev" { "build\windows-ninja-dev" }
    default { "build\windows" }
}
$configDir = if ($Preset -eq "windows-ninja-dev") { "Debug" } else { "Release" }
Write-Host "==> Done. Artefacts live in $binaryDir\LeMaster_artefacts\$configDir\"
