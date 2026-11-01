param(
    [string]$Distribution = "CTR360-XSDK"
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$fixture = Join-Path $root ("build/fetch-pin-fixture-" + [guid]::NewGuid().ToString("N"))
$source = Join-Path $fixture "source"
$shellDest = Join-Path $fixture "shell-dest"
$powershellDest = Join-Path $fixture "powershell-dest"
$shellFallbackDest = Join-Path $fixture "shell-fallback-dest"
$powershellFallbackDest = Join-Path $fixture "powershell-fallback-dest"

function Require-ExitCode {
    param([string]$Operation)
    if ($LASTEXITCODE -ne 0) {
        throw "$Operation failed with exit code $LASTEXITCODE"
    }
}

New-Item -ItemType Directory -Force $source | Out-Null
git -C $source init
Require-ExitCode "git init"
git -C $source config user.email "fixture@example.invalid"
git -C $source config user.name "Fixture"
Set-Content -LiteralPath (Join-Path $source "value.txt") -Value "pinned"
git -C $source add value.txt
git -C $source commit -m "pinned"
Require-ExitCode "pinned commit"
$pin = git -C $source rev-parse HEAD
Set-Content -LiteralPath (Join-Path $source "value.txt") -Value "newer"
git -C $source add value.txt
git -C $source commit -m "newer head"
Require-ExitCode "newer commit"
$newHead = git -C $source rev-parse HEAD

& (Join-Path $PSScriptRoot "../tools/build/fetch_deps.ps1") `
    -Name fixture -Url $source -Commit $pin -Destination $powershellDest
Require-ExitCode "PowerShell pinned fetch"
if ((git -C $powershellDest rev-parse HEAD) -ne $pin) {
    throw "PowerShell fetch did not detach at the pin."
}
& powershell -NoProfile -ExecutionPolicy Bypass `
    -File (Join-Path $PSScriptRoot "../tools/build/fetch_deps.ps1") `
    -Name fixture -Url $source -Commit $newHead -Destination $powershellDest
if ($LASTEXITCODE -ne 4) {
    throw "PowerShell did not refuse to rewrite a mismatched checkout."
}
if ((git -C $powershellDest rev-parse HEAD) -ne $pin) {
    throw "PowerShell modified an existing mismatched checkout."
}
& (Join-Path $PSScriptRoot "../tools/build/fetch_deps.ps1") `
    -Name fixture-fallback -Url $source -Commit $pin `
    -Destination $powershellFallbackDest -ForceFallback
Require-ExitCode "PowerShell fallback pinned fetch"
if ((git -C $powershellFallbackDest rev-parse HEAD) -ne $pin) {
    throw "PowerShell fallback did not select the older requested pin."
}

$wslRoot = wsl -d $Distribution -e wslpath -a $root
Require-ExitCode "wslpath"
$wslSource = wsl -d $Distribution -e wslpath -a $source
Require-ExitCode "wslpath source"
$wslDest = wsl -d $Distribution -e wslpath -a $shellDest
Require-ExitCode "wslpath destination"
$wslFallbackDest = wsl -d $Distribution -e wslpath -a $shellFallbackDest
Require-ExitCode "wslpath fallback destination"
wsl -d $Distribution -e bash "$wslRoot/tools/build/fetch_deps.sh" `
    --single fixture "file://$wslSource" $pin $wslDest
Require-ExitCode "shell pinned fetch"
if ((git -C $shellDest rev-parse HEAD) -ne $pin) {
    throw "Shell fetch did not detach at the pin."
}
wsl -d $Distribution -e bash "$wslRoot/tools/build/fetch_deps.sh" `
    --single fixture "file://$wslSource" $newHead $wslDest
if ($LASTEXITCODE -ne 4) {
    throw "Shell did not refuse to rewrite a mismatched checkout."
}
if ((git -C $shellDest rev-parse HEAD) -ne $pin) {
    throw "Shell modified an existing mismatched checkout."
}
wsl -d $Distribution -e env AZAHAR360_FORCE_FULL_FETCH=1 `
    bash "$wslRoot/tools/build/fetch_deps.sh" `
    --single fixture-fallback "file://$wslSource" $pin $wslFallbackDest
Require-ExitCode "shell fallback pinned fetch"
if ((git -C $shellFallbackDest rev-parse HEAD) -ne $pin) {
    throw "Shell fallback did not select the older requested pin."
}

Write-Output "fetch-pin fixture passed: newer HEAD=$((git -C $source rev-parse HEAD)) pin=$pin"
