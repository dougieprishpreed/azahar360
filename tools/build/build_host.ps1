param(
    [ValidateRange(1, 2)]
    [int]$Jobs = 2,
    [ValidateSet("Debug", "Release", "RelWithDebInfo")]
    [string]$Configuration = "Debug",
    [string]$Distribution = "CTR360-XSDK",
    [switch]$Native
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path
$env:CMAKE_BUILD_PARALLEL_LEVEL = "$Jobs"
$env:JOBS = "$Jobs"

try {
    (Get-Process -Id $PID).PriorityClass = "BelowNormal"
} catch {
    Write-Warning "Could not lower this process's priority."
}

if (-not $Native -and (Get-Command wsl -ErrorAction SilentlyContinue)) {
    $wslRoot = wsl -d $Distribution -e wslpath -a $root
    if ($LASTEXITCODE -eq 0 -and $wslRoot) {
        wsl -d $Distribution -e bash "$wslRoot/tools/build/build_host.sh" `
            "$Jobs" "$Configuration"
        exit $LASTEXITCODE
    }
    Write-Warning "WSL is unavailable; falling back to native CMake."
}

cmake -S $root -B (Join-Path $root "build/host") -G Ninja `
    "-DCMAKE_BUILD_TYPE=$Configuration"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build (Join-Path $root "build/host") --parallel $Jobs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

ctest --test-dir (Join-Path $root "build/host") --output-on-failure
exit $LASTEXITCODE
