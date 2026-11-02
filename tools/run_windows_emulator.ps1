param(
    [Parameter(Mandatory = $true)][string]$Content,
    [ValidateSet("Portable", "GL")]
    [string]$Variant = "Portable",
    [string]$RuntimeDirectory = "build/windows-retail/current-runtime",
    [string]$UserDirectory,
    [string]$CaptureDirectory,
    [uint64]$CaptureInterval = 300,
    [uint64]$HashInterval = 60,
    [uint64]$PressAEvery = 0,
    [string]$InputScript,
    [uint64]$MaxFrames = 0,
    [double]$MaxWallTime = 0,
    [switch]$InstallCia,
    [switch]$Headless,
    [switch]$XInput,
    [switch]$Unthrottled,
    [switch]$RecordWav,
    [ValidateSet("debug", "info", "warn", "error")]
    [string]$LogLevel = "info",
    [ValidateRange(0, 20)][int]$CpuRatePercent = 0,
    [ValidateRange(0, 32)][int]$SoftwareThreads = 0,
    [UInt64]$AffinityMask = 0
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
if ($Variant -eq "GL") {
    $exe = Join-Path $root "build/windows-gl/bin/Release/azahar360_windows_gl.exe"
} else {
    $exe = Join-Path $root "build/windows-vs/bin/Release/azahar360_windows.exe"
}
if (-not (Test-Path -LiteralPath $exe)) {
    throw "Windows emulator has not been built: $exe"
}
if ($SoftwareThreads -eq 0) {
    $SoftwareThreads = 1
}
$env:AZAHAR360_SOFTWARE_THREADS = "$SoftwareThreads"

$arguments = @(
    $Content,
    "--runtime-dir", $RuntimeDirectory,
    "--capture-interval", "$CaptureInterval",
    "--hash-interval", "$HashInterval",
    "--log-level", $LogLevel
)
if ($Variant -eq "GL") {
    $arguments += @(
        "--option", "citra_graphics_api=OpenGL",
        "--option", "citra_use_cpu_jit=disabled",
        "--option", "citra_use_shader_jit=disabled",
        "--option", "citra_use_hw_shader=disabled",
        "--option", "citra_resolution_factor=1",
        "--option", "citra_use_disk_shader_cache=disabled",
        "--option", "citra_is_new_3ds=Old 3DS"
    )
}
if ($UserDirectory) { $arguments += @("--user-dir", $UserDirectory) }
if ($CaptureDirectory) { $arguments += @("--capture-dir", $CaptureDirectory) }
if ($PressAEvery -ne 0) { $arguments += @("--press-a-every", "$PressAEvery") }
if ($InputScript) { $arguments += @("--input-script", $InputScript) }
if ($MaxFrames -ne 0) { $arguments += @("--max-frames", "$MaxFrames") }
if ($MaxWallTime -gt 0) { $arguments += @("--max-wall-time", "$MaxWallTime") }
if ($InstallCia) { $arguments += "--install-cia" }
if ($Headless) { $arguments += "--headless" }
if ($XInput) { $arguments += "--xinput" }
if ($Unthrottled) { $arguments += "--unthrottled" }
if ($RecordWav) { $arguments += "--record-wav" }

$mode = if ($CpuRatePercent -gt 0) { "Rate" } else { "Affinity" }
& (Join-Path $PSScriptRoot "run_with_cpu_cap.ps1") `
    -FilePath $exe `
    -ArgumentList $arguments `
    -WorkingDirectory $root `
    -Mode $mode `
    -CpuRatePercent $CpuRatePercent `
    -AffinityMask $AffinityMask
exit $LASTEXITCODE
