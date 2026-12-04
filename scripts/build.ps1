param(
    [string]$WindhawkPath = 'C:\Program Files\Windhawk',
    [ValidateSet('x86','x64')][string[]]$Architecture = @(),
    [switch]$Test
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $projectRoot 'build'
[void](New-Item -ItemType Directory -Force -Path $buildDir)
$compiler = Join-Path $WindhawkPath 'Compiler\bin\clang++.exe'
if (-not (Test-Path -LiteralPath $compiler)) { throw "Windhawk compiler not found: $compiler" }
$engine = Get-ChildItem -LiteralPath (Join-Path $WindhawkPath 'Engine') -Directory |
    Where-Object { $_.Name -match '^\d+\.\d+\.\d+$' } |
    Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
if (-not $engine) { throw 'Windhawk engine not found' }
if (-not $Architecture.Count) {
    $Architecture = @()
    if (Test-Path -LiteralPath (Join-Path $engine.FullName '32\windhawk.dll')) { $Architecture += 'x86' }
    if (Test-Path -LiteralPath (Join-Path $engine.FullName '64\windhawk.dll')) { $Architecture += 'x64' }
    if (-not $Architecture.Count) { throw 'No supported Windhawk import libraries found' }
}
$common = @('-std=c++23', '-O2',
    '-DUNICODE', '-D_UNICODE', '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00',
    '-D_WIN32_IE=0x0A00', '-DNTDDI_VERSION=0x0A000008', '-D__USE_MINGW_ANSI_STDIO=0',
    '-Wall', '-Wextra', '-Werror', '-Wno-missing-field-initializers')
$source = Join-Path $projectRoot 'mods\app-theme-toggler-tray.wh.cpp'
$sourceText = (Get-Content -LiteralPath $source -Raw).Replace("`r`n", "`n")
$modVersion = [regex]::Match($sourceText, '(?m)^// @version\s+(\S+)').Groups[1].Value
if (-not $modVersion) { throw 'Source metadata does not declare a version' }
if ($Test) {
    # Keep test adapters outside the catalog file. Compile its unchanged feature
    # code; the actual DLL above still compiles the complete canonical launcher.
    $marker = ('/' * 80) + "`n// Windhawk tool mod implementation"
    $launcherStart = $sourceText.IndexOf($marker, [StringComparison]::Ordinal)
    if ($launcherStart -lt 0) { throw 'Canonical tool launcher marker not found' }
    [IO.File]::WriteAllText((Join-Path $buildDir 'theme-tray-under-test.hpp'),
        $sourceText.Substring(0, $launcherStart), [Text.UTF8Encoding]::new($false))
}
$previousTmp = $env:TMP
$previousTemp = $env:TEMP
$env:TMP = $buildDir
$env:TEMP = $buildDir
try {
foreach ($arch in $Architecture) {
    $target = if ($arch -eq 'x86') { 'i686-w64-mingw32' } else { 'x86_64-w64-mingw32' }
    $engineFolder = if ($arch -eq 'x86') { '32' } else { '64' }
    $engineLibrary = Join-Path $engine.FullName "$engineFolder\windhawk.lib"
    if (-not (Test-Path -LiteralPath $engineLibrary)) {
        # MinGW can link exports directly from the beta's engine DLL.
        $engineLibrary = Join-Path $engine.FullName "$engineFolder\windhawk.dll"
    }
    if (-not (Test-Path -LiteralPath $engineLibrary)) {
        throw "The selected Windhawk installation has no $arch SDK; use an installation containing it."
    }
    $suffix = if ($arch -eq 'x86') { '-x86' } else { '' }
    $declaredArch = if ($arch -eq 'x86') { 'x86' } else { 'x86-64' }
    # No architecture entries means both x86 and x86-64 in Windhawk. The
    # upstream catalog requires tool mods to use that default.
    $hasArchitecture = Select-String -LiteralPath $source -Pattern '^// @architecture\s+' -Quiet
    if ($hasArchitecture -and -not (Select-String -LiteralPath $source -Pattern "^// @architecture\s+$declaredArch\s*$" -Quiet)) {
        throw "Source metadata does not declare host architecture: $declaredArch"
    }
    $archArgs = $common + @('-target', $target)
    $modArgs = $archArgs + @('-shared', '-DWH_MOD', '-DWH_MOD_ID=L"app-theme-toggler-tray"',
        ('-DWH_MOD_VERSION=L"' + $modVersion + '"'), '-include', 'windhawk_api.h',
        $source, $engineLibrary,
        '-lshell32', '-ladvapi32', '-lgdi32', '-luser32', '-Wl,--export-all-symbols',
        '-o', (Join-Path $buildDir "app-theme-toggler-tray$suffix.dll"))
& $compiler @modArgs
if ($LASTEXITCODE -ne 0) { throw "Mod compilation failed: $LASTEXITCODE" }
Write-Output "PASS: $arch mod compiled and linked against installed Windhawk SDK (warnings are errors)."
if ($Test) {
    $testExe = Join-Path $buildDir "theme-tray-tests$suffix.exe"
    & $compiler @archArgs '-static' (Join-Path $projectRoot 'tests\theme-tray-tests.cpp') `
        '-lshell32' '-ladvapi32' '-lgdi32' '-luser32' '-o' $testExe
    if ($LASTEXITCODE -ne 0) { throw "Test compilation failed: $LASTEXITCODE" }
    & $testExe
    if ($LASTEXITCODE -ne 0) { throw "Tests failed: $LASTEXITCODE" }
}
}
} finally {
    $env:TMP = $previousTmp
    $env:TEMP = $previousTemp
}
