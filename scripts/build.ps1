param(
    [string]$WindhawkPath = 'C:\Program Files\Windhawk',
    [ValidateSet('x86','x64')][string[]]$Architecture = @('x86','x64'),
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
$common = @('-std=c++23', '-O2',
    '-DUNICODE', '-D_UNICODE', '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00',
    '-D_WIN32_IE=0x0A00', '-DNTDDI_VERSION=0x0A000008', '-D__USE_MINGW_ANSI_STDIO=0',
    '-Wall', '-Wextra', '-Werror', '-Wno-missing-field-initializers')
$source = Join-Path $projectRoot 'mods\app-theme-toggler-tray.wh.cpp'
$modVersion = [regex]::Match((Get-Content -LiteralPath $source -Raw), '(?m)^// @version\s+(\S+)').Groups[1].Value
if (-not $modVersion) { throw 'Source metadata does not declare a version' }
$previousTmp = $env:TMP
$previousTemp = $env:TEMP
$env:TMP = $buildDir
$env:TEMP = $buildDir
try {
foreach ($arch in $Architecture) {
    $target = if ($arch -eq 'x86') { 'i686-w64-mingw32' } else { 'x86_64-w64-mingw32' }
    $engineFolder = if ($arch -eq 'x86') { '32' } else { '64' }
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
        $source, (Join-Path $engine.FullName "$engineFolder\windhawk.lib"),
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
