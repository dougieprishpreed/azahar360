param(
    [switch]$VerifyOnly,
    [switch]$ScratchGitSelfTest
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path
$azahar = Join-Path $root "external/azahar"
$pin = "e3c916e41a36ae19f7daa8a98e05492873944071"
$patchDirectory = Join-Path $root "patches/azahar"

function Invoke-GitCapture {
    param(
        [Parameter(Mandatory = $true)][string]$Repository,
        [Parameter(Mandatory = $true)][string[]]$Arguments
    )
    $output = & git -c filter.lfs.process= -c filter.lfs.smudge= `
        -c filter.lfs.required=false -C $Repository @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "git -C $Repository $($Arguments -join ' ') failed"
    }
    return @($output)
}

function Normalize-RelativePath {
    param([string]$Path)
    return $Path.Replace("\", "/").TrimEnd("/")
}

function Invoke-ScratchGit {
    param(
        [Parameter(Mandatory = $true)][string]$Path,
        [Parameter(Mandatory = $true)][string[]]$Arguments
    )
    $environmentNames = @(
        "GIT_DIR",
        "GIT_WORK_TREE",
        "GIT_INDEX_FILE",
        "GIT_OBJECT_DIRECTORY",
        "GIT_ALTERNATE_OBJECT_DIRECTORIES",
        "GIT_COMMON_DIR",
        "GIT_CEILING_DIRECTORIES"
    )
    $saved = @{}
    foreach ($name in $environmentNames) {
        $saved[$name] = [Environment]::GetEnvironmentVariable($name, "Process")
        Remove-Item -LiteralPath "Env:$name" -ErrorAction SilentlyContinue
    }
    $env:GIT_CEILING_DIRECTORIES = Split-Path -Parent $Path
    try {
        $output = & git -C $Path @Arguments
        if ($LASTEXITCODE -ne 0) {
            throw "git -C $Path $($Arguments -join ' ') failed"
        }
        return @($output | Where-Object { $null -ne $_ })
    } finally {
        foreach ($name in $environmentNames) {
            Remove-Item -LiteralPath "Env:$name" -ErrorAction SilentlyContinue
            if ($null -ne $saved[$name]) {
                [Environment]::SetEnvironmentVariable(
                    $name, [string]$saved[$name], "Process")
            }
        }
    }
}

if ($ScratchGitSelfTest) {
    $testRoot = Join-Path $root (
        "build/prepare-azahar-scratch-test-$([Guid]::NewGuid().ToString('N'))")
    $scratch = Join-Path $testRoot "repos/top"
    New-Item -ItemType Directory -Force -Path $scratch | Out-Null
    [IO.File]::WriteAllText(
        (Join-Path $scratch "tracked.txt"), "old`n",
        (New-Object Text.UTF8Encoding($false)))
    $patchPath = Join-Path $testRoot "change.patch"
    [IO.File]::WriteAllText(
        $patchPath,
        "diff --git a/tracked.txt b/tracked.txt`n" +
        "--- a/tracked.txt`n" +
        "+++ b/tracked.txt`n" +
        "@@ -1 +1 @@`n" +
        "-old`n" +
        "+new`n",
        (New-Object Text.UTF8Encoding($false)))
    Invoke-ScratchGit -Path $scratch -Arguments @(
        "apply", "--whitespace=error-all", $patchPath) | Out-Null
    if ([IO.File]::ReadAllText((Join-Path $scratch "tracked.txt")) -ne
        "new`n") {
        throw "scratch-git self-test did not apply into scratch"
    }
    $numstat = @(Invoke-ScratchGit -Path $scratch -Arguments @(
        "apply", "--numstat", $patchPath))
    if (-not ($numstat -match '^\S+\s+\S+\s+tracked\.txt$')) {
        throw "scratch-git self-test numstat was empty or wrong: $numstat"
    }
    Write-Host "scratch-git self-test: PASS numstat=$($numstat -join '; ')"
    exit 0
}

if (-not (Test-Path (Join-Path $azahar ".git"))) {
    throw "Azahar is not initialized at $azahar"
}

$head = ((Invoke-GitCapture $azahar @("rev-parse", "HEAD")) -join "`n").Trim()
if ($head -ne $pin) {
    throw "Azahar HEAD is $head; expected $pin"
}

$repositories = @()
$repositories += [pscustomobject]@{
    Relative = ""
    Path = $azahar
    Commit = $head
}

$gitlinks = Invoke-GitCapture $azahar @(
    "ls-tree", "-r", "HEAD", "--", "externals", "dist/compatibility_list"
)
foreach ($record in $gitlinks) {
    if ($record -notmatch '^160000 commit ([0-9a-f]{40})\t(.+)$') {
        continue
    }
    $expected = $Matches[1]
    $relative = Normalize-RelativePath $Matches[2]
    $module = Join-Path $azahar $relative
    if (-not (Test-Path (Join-Path $module ".git"))) {
        throw "Azahar submodule $relative is not initialized"
    }
    $actual = ((Invoke-GitCapture $module @("rev-parse", "HEAD")) -join "`n").Trim()
    if ($actual -ne $expected) {
        throw "Azahar submodule $relative is $actual; expected $expected"
    }
    $repositories += [pscustomobject]@{
        Relative = $relative
        Path = $module
        Commit = $expected
    }
}
if ($repositories.Count -le 1) {
    throw "No Azahar submodule gitlinks were found"
}

$patchFiles = @(Get-ChildItem -LiteralPath $patchDirectory -Recurse -File `
    -Filter "*.patch" | Sort-Object FullName)
if ($patchFiles.Count -eq 0) {
    throw "No Azahar patches found in $patchDirectory"
}

$patches = @()
foreach ($patch in $patchFiles) {
    $relative = Normalize-RelativePath (
        [IO.Path]::GetRelativePath($patchDirectory, $patch.FullName))
    $owner = ""
    foreach ($repository in $repositories) {
        if ($repository.Relative -and
            $relative.StartsWith($repository.Relative + "/",
                [StringComparison]::Ordinal) -and
            $repository.Relative.Length -gt $owner.Length) {
            $owner = $repository.Relative
        }
    }
    $patches += [pscustomobject]@{
        File = $patch
        Relative = $relative
        Owner = $owner
    }
}

$checkRoot = Join-Path $root "build/azahar-patch-check"
if (Test-Path -LiteralPath $checkRoot) {
    $resolvedCheck = (Resolve-Path -LiteralPath $checkRoot).Path
    $resolvedBuild = (Resolve-Path -LiteralPath (Join-Path $root "build")).Path
    if (-not $resolvedCheck.StartsWith(
            $resolvedBuild + [IO.Path]::DirectorySeparatorChar,
            [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to replace unexpected patch-check path: $resolvedCheck"
    }
    Remove-Item -LiteralPath $resolvedCheck -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $checkRoot | Out-Null

$expectedByRepository = @{}
foreach ($repository in $repositories) {
    $key = if ($repository.Relative) {
        $repository.Relative.Replace("/", "__")
    } else {
        "top"
    }
    $checkPath = Join-Path (Join-Path $checkRoot "repos") $key
    New-Item -ItemType Directory -Force -Path $checkPath | Out-Null
    $archive = Join-Path $checkRoot "$key.zip"
    & git -c filter.lfs.process= -c filter.lfs.smudge= `
        -c filter.lfs.required=false -C $repository.Path archive --format=zip `
        --output=$archive HEAD
    if ($LASTEXITCODE -ne 0) {
        throw "Could not archive $($repository.Relative)"
    }
    Expand-Archive -LiteralPath $archive -DestinationPath $checkPath -Force

    $expected = @()
    foreach ($patch in @($patches | Where-Object {
                $_.Owner -eq $repository.Relative
            })) {
        try {
            Invoke-ScratchGit -Path $checkPath -Arguments @(
                "apply", "--whitespace=error-all", $patch.File.FullName
            ) | Out-Null
            $numstat = @(Invoke-ScratchGit -Path $checkPath -Arguments @(
                "apply", "--numstat", $patch.File.FullName))
            if ($numstat.Count -eq 0) {
                throw "Patch $($patch.Relative) produced no changed-path statistics"
            }
        } catch {
            throw "Patch $($patch.Relative) does not apply to $(
                if ($repository.Relative) { $repository.Relative } else { "Azahar" }
            ): $($_.Exception.Message)"
        }
        foreach ($line in @($numstat)) {
            if ($line -notmatch '^\S+\s+\S+\s+(.+)$') {
                throw "Unsupported patch statistic in $($patch.Relative): $line"
            }
            $expected += Normalize-RelativePath $Matches[1]
        }
    }
    $expectedByRepository[$repository.Relative] = @(
        $expected | Where-Object { $_ } | Sort-Object -Unique)
}

function Get-RepositoryState {
    param(
        [Parameter(Mandatory = $true)]$Repository,
        [Parameter(Mandatory = $true)][string]$CheckPath
    )
    $changed = Invoke-GitCapture $Repository.Path @(
        "diff", "--name-only", "--ignore-submodules=all", "HEAD", "--"
    )
    $untracked = Invoke-GitCapture $Repository.Path @(
        "ls-files", "--others", "--exclude-standard"
    )
    $actual = @(
        @($changed) + @($untracked) |
            Where-Object { $_ } |
            ForEach-Object { Normalize-RelativePath $_ } |
            Sort-Object -Unique
    )
    $expected = @($expectedByRepository[$Repository.Relative])
    $setDifference = @(Compare-Object -ReferenceObject $actual `
        -DifferenceObject $expected)
    if ($setDifference.Count -ne 0) {
        return [pscustomobject]@{
            Matches = $false
            Actual = $actual
            Expected = $expected
            Reason = "changed-file set differs from patch queue"
        }
    }
    foreach ($relative in $expected) {
        $actualPath = Join-Path $Repository.Path $relative
        $expectedPath = Join-Path $CheckPath $relative
        $actualExists = Test-Path -LiteralPath $actualPath
        $expectedExists = Test-Path -LiteralPath $expectedPath
        if ($actualExists -ne $expectedExists) {
            return [pscustomobject]@{
                Matches = $false
                Actual = $actual
                Expected = $expected
                Reason = "existence mismatch at $relative"
            }
        }
        if ($actualExists -and
            (Get-FileHash -Algorithm SHA256 -LiteralPath $actualPath).Hash -ne
            (Get-FileHash -Algorithm SHA256 -LiteralPath $expectedPath).Hash) {
            return [pscustomobject]@{
                Matches = $false
                Actual = $actual
                Expected = $expected
                Reason = "content mismatch at $relative"
            }
        }
    }
    return [pscustomobject]@{
        Matches = $true
        Actual = $actual
        Expected = $expected
        Reason = ""
    }
}

$states = @{}
$allApplied = $true
$repositoriesToApply = @()
$invalidRepositories = @()
foreach ($repository in $repositories) {
    $key = if ($repository.Relative) {
        $repository.Relative.Replace("/", "__")
    } else {
        "top"
    }
    $state = Get-RepositoryState $repository (Join-Path $checkRoot "repos/$key")
    $states[$repository.Relative] = $state
    if (-not $state.Matches) {
        $allApplied = $false
        if ($state.Actual.Count -eq 0) {
            $repositoriesToApply += $repository
        } else {
            $invalidRepositories += $repository
        }
    }
}

if (-not $allApplied) {
    if ($invalidRepositories.Count -ne 0) {
        $details = foreach ($repository in $repositories) {
            $state = $states[$repository.Relative]
            if (-not $state.Matches -and $state.Actual.Count -ne 0) {
                $name = if ($repository.Relative) {
                    $repository.Relative
                } else {
                    "external/azahar"
                }
                "$name ($($state.Reason))"
            }
        }
        throw "Azahar is neither clean nor at the complete reviewed patch queue: $(
            $details -join '; ')"
    }
    if ($VerifyOnly) {
        throw "The reviewed patch queue is not applied to: $(
            ($repositoriesToApply | ForEach-Object {
                if ($_.Relative) { $_.Relative } else { "external/azahar" }
            }) -join ', '
        )"
    }
    foreach ($patch in $patches) {
        $owner = @($repositoriesToApply | Where-Object {
                    $_.Relative -eq $patch.Owner
                })
        if ($owner.Count -eq 0) {
            continue
        }
        $repository = @($repositories | Where-Object {
                    $_.Relative -eq $patch.Owner
                })[0]
        & git -C $repository.Path apply --whitespace=error-all `
            $patch.File.FullName
        if ($LASTEXITCODE -ne 0) {
            throw "Failed to apply $($patch.Relative)"
        }
        Write-Host "applied: $($patch.Relative)"
    }
    foreach ($repository in $repositories) {
        $key = if ($repository.Relative) {
            $repository.Relative.Replace("/", "__")
        } else {
            "top"
        }
        $state = Get-RepositoryState $repository (
            Join-Path $checkRoot "repos/$key")
        if (-not $state.Matches) {
            throw "Post-apply mismatch for $(
                if ($repository.Relative) { $repository.Relative } else { "Azahar" }
            ): $($state.Reason)"
        }
    }
} else {
    foreach ($patch in $patches) {
        Write-Host "already applied: $($patch.Relative)"
    }
}

if ($VerifyOnly) {
    $statusPath = Join-Path $checkRoot "provenance.md"
} else {
    $logDirectory = Join-Path $root "docs/evidence"
    New-Item -ItemType Directory -Force -Path $logDirectory | Out-Null
    $statusPath = Join-Path $logDirectory "azahar-submodules.md"
}
$lines = @(
    "# Azahar Patch-Queue Provenance",
    "",
    "- Azahar pin: ``$pin``",
    "- Verified initialized repositories: ``$($repositories.Count)``",
    "- Each initialized submodule HEAD was compared with its recorded gitlink.",
    "- Every queue patch was applied to a clean archive of its owning repository before comparison.",
    "",
    "## Repositories",
    "",
    "| Path | Commit |",
    "|---|---|"
)
foreach ($repository in $repositories) {
    $path = if ($repository.Relative) {
        $repository.Relative
    } else {
        "external/azahar"
    }
    $lines += "| ``$path`` | ``$($repository.Commit)`` |"
}
$lines += @("", "## Patch Queue", "", "| Patch | Target | SHA-256 |", "|---|---|---|")
foreach ($patch in $patches) {
    $target = if ($patch.Owner) { $patch.Owner } else { "external/azahar" }
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $patch.File.FullName).Hash
    $lines += "| ``$($patch.Relative)`` | ``$target`` | ``$hash`` |"
}
Set-Content -LiteralPath $statusPath -Value $lines -Encoding ascii
Write-Host "verified $head, $($repositories.Count - 1) declared submodule gitlinks, and $($patches.Count) queued patches"
if ($VerifyOnly) {
    Write-Host "provenance: $statusPath"
}
