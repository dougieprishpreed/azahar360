param(
    [string]$Root = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path,
    [string]$Name = "",
    [string]$Url = "",
    [string]$Commit = "",
    [string]$Destination = "",
    [switch]$ForceFallback
)

$ErrorActionPreference = "Stop"

function Fetch-Pinned {
    param(
        [string]$Name,
        [string]$Url,
        [string]$Commit,
        [string]$Path
    )

    if (Test-Path (Join-Path $Path ".git")) {
        $existing = git -C $Path rev-parse HEAD
        if ($LASTEXITCODE -ne 0 -or $existing -ne $Commit) {
            [Console]::Error.WriteLine(
                "$Path is at '$existing', expected $Commit; refusing to rewrite it.")
            exit 4
        }
        Write-Output "$Name $existing (existing)"
        return
    }
    if (Test-Path $Path) {
        [Console]::Error.WriteLine(
            "$Path exists but is not a Git checkout; refusing to rewrite it.")
        exit 4
    }

    New-Item -ItemType Directory -Force (Split-Path -Parent $Path) | Out-Null
    git init $Path
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    git -C $Path remote add origin $Url
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

    $directFetchOk = $false
    if (-not $ForceFallback) {
        git -C $Path fetch --depth 1 --filter=blob:none origin $Commit
        $directFetchOk = $LASTEXITCODE -eq 0
    }
    if (-not $directFetchOk) {
        Write-Warning "Server refused direct pinned-SHA fetch; fetching reachable history."
        git -C $Path fetch --filter=blob:none origin
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    git -C $Path checkout --detach $Commit | Out-Null
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $actual = git -C $Path rev-parse HEAD
    if ($actual -ne $Commit) {
        [Console]::Error.WriteLine(
            "$Name resolved to $actual, expected $Commit.")
        exit 4
    }
    Write-Output "$Name $actual"
}

if ($Name -or $Url -or $Commit -or $Destination) {
    if (-not ($Name -and $Url -and $Commit -and $Destination)) {
        throw "Use all of -Name, -Url, -Commit and -Destination together."
    }
    Fetch-Pinned $Name $Url $Commit $Destination
    exit $LASTEXITCODE
}

$pinned = [ordered]@{
    "azahar" = @("https://github.com/azahar-emu/azahar.git", "e3c916e41a36ae19f7daa8a98e05492873944071")
    "xsdk" = @("https://github.com/xenosworks/xsdk.git", "8c58c7a3fb37bb261c5a11a8a1f4fa8a8bfd0d28")
    "vulkan4xenon" = @("https://github.com/xenosworks/vulkan4xenon.git", "df25dc50e6296d89822626b433f4080db05bccc8")
    "libretro-common" = @("https://github.com/libretro/libretro-common.git", "d9597c359a5ca8399a4e244f816e7e975a92a2aa")
}

New-Item -ItemType Directory -Force (Join-Path $Root "external") | Out-Null
foreach ($key in $pinned.Keys) {
    Fetch-Pinned $key $pinned[$key][0] $pinned[$key][1] `
        (Join-Path (Join-Path $Root "external") $key)
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
