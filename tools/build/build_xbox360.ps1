param(
    [ValidateRange(1, 2)]
    [int]$Jobs = 2,
    [string]$Distribution = "CTR360-XSDK"
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path
$wslRoot = wsl -d $Distribution -e wslpath -a $root
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

wsl -d $Distribution -e bash "$wslRoot/tools/build/build_xbox360.sh" "$Jobs"
exit $LASTEXITCODE
