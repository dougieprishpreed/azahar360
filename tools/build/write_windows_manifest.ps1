param(
    [string]$BuildDirectory = "build/windows-vs",
    [ValidateSet("Portable", "GL")]
    [string]$Variant = "Portable",
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path
$build = (Resolve-Path (Join-Path $root $BuildDirectory)).Path
$azahar = Join-Path $root "external/azahar"
$target = if ($Variant -eq "GL") { "azahar360_windows_gl" } else { "azahar360_windows" }
$exe = Join-Path $build "bin/$Configuration/$target.exe"
$map = Join-Path $build "bin/$Configuration/$target.map"
if (-not (Test-Path -LiteralPath $exe)) {
    throw "Windows executable not found: $exe"
}

$cache = @{}
Get-Content -LiteralPath (Join-Path $build "CMakeCache.txt") | ForEach-Object {
    if ($_ -match '^([^:=]+)(?::[^=]+)?=(.*)$') {
        $cache[$Matches[1]] = $Matches[2]
    }
}

$compilerPath = $cache["CMAKE_CXX_COMPILER"]
if (-not $compilerPath) {
    $compilerFile = Get-ChildItem -LiteralPath (Join-Path $build "CMakeFiles") `
        -Recurse -Filter "CMakeCXXCompiler.cmake" | Select-Object -First 1
    if ($compilerFile) {
        $compilerText = Get-Content -LiteralPath $compilerFile.FullName -Raw
        if ($compilerText -match 'set\(CMAKE_CXX_COMPILER\s+"([^"]+)"') {
            $compilerPath = $Matches[1]
        }
    }
}
if (-not $compilerPath) {
    throw "Could not resolve CMAKE_CXX_COMPILER from the Visual Studio build"
}
$compiler = Get-Item -LiteralPath $compilerPath
$exeItem = Get-Item -LiteralPath $exe
$exeHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $exe).Hash
$mapMatches = if (Test-Path -LiteralPath $map) {
    @(Select-String -LiteralPath $map `
        -Pattern 'Dynarmic|Xbyak' -CaseSensitive:$false).Count
} else {
    "NO_MAP"
}
$glSymbolMatches = if (Test-Path -LiteralPath $map) {
    @(Select-String -LiteralPath $map `
        -Pattern 'glad|renderer_opengl' -CaseSensitive:$false).Count
} else {
    "NO_MAP"
}

$lines = @(
    "# Azahar360 Windows Build Manifest",
    "",
    "Generated UTC: $([DateTime]::UtcNow.ToString('o'))",
    "Project commit: $(& git -C $root rev-parse HEAD)",
    "Azahar pin: $(& git -C $azahar rev-parse HEAD)",
    "Generator: $($cache['CMAKE_GENERATOR'])",
    "Variant: $Variant",
    "Backend label: $(if ($Variant -eq 'GL') { 'Windows GL iteration backend (not V4X/PowerPC evidence)' } else { 'Portable software reference' })",
    "Build configuration: $Configuration",
    "C++ compiler: $($compiler.FullName)",
    "Compiler file version: $($compiler.VersionInfo.FileVersion)",
    "Target architecture: GENERIC",
    "ENABLE_LIBRETRO: $($cache['ENABLE_LIBRETRO'])",
    "ENABLE_GENERIC: $($cache['ENABLE_GENERIC'])",
    "ENABLE_SOFTWARE_RENDERER: $($cache['ENABLE_SOFTWARE_RENDERER'])",
    "ENABLE_OPENGL: $($cache['ENABLE_OPENGL'])",
    "ENABLE_VULKAN: $($cache['ENABLE_VULKAN'])",
    "ENABLE_SSE42: $($cache['ENABLE_SSE42'])",
    "ENABLE_LTO: $($cache['ENABLE_LTO'])",
    "ENABLE_BUILTIN_KEYBLOB: $($cache['ENABLE_BUILTIN_KEYBLOB'])",
    "CRYPTOPP_DISABLE_ASM: $($cache['CRYPTOPP_DISABLE_ASM'])",
    "CITRA_WARNINGS_AS_ERRORS: $($cache['CITRA_WARNINGS_AS_ERRORS'])",
    "Executable: $($exeItem.FullName)",
    "Executable bytes: $($exeItem.Length)",
    "Executable SHA-256: $exeHash",
    "AZAHAR360_WINDOWS_GL: $($cache['AZAHAR360_WINDOWS_GL'])",
    "citra_graphics_api: $(if ($Variant -eq 'GL') { 'OpenGL (explicit, not Auto)' } else { 'Software' })",
    "citra_use_hw_shader: disabled (unless overridden in a labelled run)",
    "citra_use_shader_jit: disabled",
    "citra_use_cpu_jit: disabled",
    "citra_resolution_factor: 1",
    "citra_use_disk_shader_cache: disabled",
    "citra_is_new_3ds: Old 3DS",
    "Software worker default: 2",
    "Software worker override: AZAHAR360_SOFTWARE_THREADS (1-32)",
    "Link-map case-insensitive Dynarmic/Xbyak text matches: $mapMatches",
    "Link-map case-insensitive glad/OpenGL renderer text matches: $glSymbolMatches",
    "Link-map note: the expected only match is the core diagnostic string; no code symbol is accepted by review.",
    "",
    "## Patch SHA-256",
    ""
)
Get-ChildItem -LiteralPath (Join-Path $root "patches/azahar") -Filter "*.patch" |
    Sort-Object Name | ForEach-Object {
        $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName).Hash
        $lines += "- $($_.Name): $hash"
    }
$lines += @(
    "",
    "## Azahar-declared submodule gitlinks",
    "",
    "These are gitlinks recorded directly by the pinned Azahar tree. The pinned",
    "Azahar recursive inventory contains 52 submodules; this table intentionally",
    "does not enumerate nested submodule descendants.",
    ""
)
$links = & git -C $azahar ls-tree -r HEAD -- externals dist/compatibility_list
foreach ($record in $links) {
    if ($record -match '^160000 commit ([0-9a-f]{40})\t(.+)$') {
        $lines += "- $($Matches[2]): $($Matches[1])"
    }
}

$manifest = Join-Path $build "build-manifest.txt"
Set-Content -LiteralPath $manifest -Value $lines -Encoding ascii
Write-Output $manifest
