# Builds DesktopCat. Examples:
#   .\build.ps1                       release build in build\
#   .\build.ps1 -Test                 build everything and run the tests
#   .\build.ps1 -Target dc_stage -BuildDir build-stage
param(
    [string]$Target = "all",
    [string]$BuildDir = "build",
    [string]$Config = "Release",
    [switch]$Test
)
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "Visual Studio C++ Build Tools not found" }
if ($env:VSCMD_ARG_TGT_ARCH -ne "x64") {
    cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul 2>&1 && set" | ForEach-Object {
        if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($matches[1])" -Value $matches[2] }
    }
}
$cmakeDir = "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake"
$cmake = "$cmakeDir\CMake\bin\cmake.exe"
$ninja = "$cmakeDir\Ninja\ninja.exe"
$out = Join-Path $root $BuildDir
if (-not (Test-Path "$out\build.ninja")) {
    & $cmake -S $root -B $out -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" "-DCMAKE_BUILD_TYPE=$Config" -DCMAKE_CXX_COMPILER=cl | Out-Null
    if ($LASTEXITCODE) { & $cmake -S $root -B $out; exit 1 }
}
& $cmake --build $out --target $Target
if ($LASTEXITCODE) { exit $LASTEXITCODE }
if ($Test) { & "$cmakeDir\CMake\bin\ctest.exe" --test-dir $out --output-on-failure -j 8; exit $LASTEXITCODE }
