param(
    [ValidateSet("RelWithDebInfo", "Release", "Debug")]
    [string]$Configuration = "Release",
    [ValidateSet("Portable", "GL")]
    [string]$Variant = "Portable",
    [string]$Target = "",
    [switch]$RunTests,
    [UInt64]$AffinityMask = 0
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path
$buildDirectory = if ($Variant -eq "GL") { "build/windows-gl" } else { "build/windows-vs" }
if (-not $Target) {
    $Target = if ($Variant -eq "GL") { "azahar360_windows_gl" } else { "azahar360_windows" }
}
$build = Join-Path $root $buildDirectory
$vs = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
if (-not (Test-Path -LiteralPath $vs)) {
    throw "Visual Studio 2022 Build Tools was not found"
}

$glOption = if ($Variant -eq "GL") { "ON" } else { "OFF" }
$commands = @(
    "@echo off",
    "call `"$vs`" -arch=x64 >nul || exit /b 1",
    "set CMAKE_BUILD_PARALLEL_LEVEL=1",
    "set JOBS=2",
    "cmake -S `"$root`" -B `"$build`" -G `"Visual Studio 17 2022`" -A x64 -DAZAHAR360_WITH_AZAHAR=ON -DAZAHAR360_BUILD_TESTS=ON -DAZAHAR360_BUILD_XBOX360=OFF -DAZAHAR360_WINDOWS_GL=$glOption || exit /b 1",
    "cmake --build `"$build`" --config $Configuration --target $Target --parallel 1 -- /m:1 /p:CL_MPCount=2 || exit /b 1"
)
if ($RunTests) {
    $commands += "cmake --build `"$build`" --config $Configuration --target azahar360_unit_tests azahar360_integration azahar360_azahar_portability_tests --parallel 1 -- /m:1 /p:CL_MPCount=2 || exit /b 1"
    $commands += "ctest --test-dir `"$build`" -C $Configuration --output-on-failure || exit /b 1"
}
$commands += "exit /b 0"
$scriptDirectory = Join-Path $root "build/launcher"
New-Item -ItemType Directory -Force -Path $scriptDirectory | Out-Null
$scriptPath = Join-Path $scriptDirectory "build-windows-azahar.cmd"
Set-Content -LiteralPath $scriptPath -Value $commands -Encoding ascii

& (Join-Path $PSScriptRoot "../run_with_cpu_cap.ps1") `
    -FilePath "cmd.exe" `
    -ArgumentList @("/d", "/c", $scriptPath) `
    -WorkingDirectory $root `
    -Mode Affinity `
    -AffinityMask $AffinityMask `
    -BackgroundConsole
if ($LASTEXITCODE -eq 0) {
    & (Join-Path $PSScriptRoot "write_windows_manifest.ps1") `
        -BuildDirectory $buildDirectory `
        -Variant $Variant `
        -Configuration $Configuration
}
exit $LASTEXITCODE
