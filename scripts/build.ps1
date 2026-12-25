param(
    [ValidateSet('Debug', 'Release', 'RelWithDebInfo')]
    [string]$Configuration = 'Release',
    [ValidateSet('x64', 'x86', 'arm64')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $repoRoot "build\$Architecture"

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) {
    throw "vswhere.exe not found: $vswhere"
}

$tools = if ($Architecture -eq 'arm64') { 'ARM64' } else { 'x86.x64' }
$vsInstall = & $vswhere -latest -products * -requires "Microsoft.VisualStudio.Component.VC.Tools.$tools" -property installationPath
if ([string]::IsNullOrWhiteSpace($vsInstall)) {
    throw "Visual Studio C++ build tools for $Architecture not found."
}

$vcvars = Join-Path $vsInstall 'VC\Auxiliary\Build\vcvarsall.bat'
if (-not (Test-Path $vcvars)) {
    throw "vcvarsall.bat not found: $vcvars"
}
# vcvarsall.bat calls a toolset <this PC>_<target>, or just <target> if both are the same.
$thisPc = "$([Runtime.InteropServices.RuntimeInformation]::OSArchitecture)".ToLowerInvariant()
$toolset = if ($Architecture -eq $thisPc) { $Architecture } else { "${thisPc}_$Architecture" }

$cache = Join-Path $buildDir 'CMakeCache.txt'
if (Test-Path $cache) {
    $cacheText = Get-Content -Raw $cache
    if ($cacheText -notmatch 'CMAKE_GENERATOR:INTERNAL=Ninja') {
        Remove-Item -LiteralPath $buildDir -Recurse -Force
    }
}

$configure = "call `"$vcvars`" $toolset >nul && cmake -S `"$repoRoot`" -B `"$buildDir`" -G Ninja -DCMAKE_BUILD_TYPE=$Configuration"
$build = "call `"$vcvars`" $toolset >nul && cmake --build `"$buildDir`" --parallel"
$test = "call `"$vcvars`" $toolset >nul && ctest --test-dir `"$buildDir`" --output-on-failure"

cmd /c $configure
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }
cmd /c $build
if ($LASTEXITCODE -ne 0) { throw "CMake build failed." }
if ($Architecture -eq 'arm64' -and $thisPc -ne 'arm64') {
    Write-Warning 'The unit tests were skipped: ARM64 programs only run on an ARM64 PC.'
} else {
    cmd /c $test
    if ($LASTEXITCODE -ne 0) { throw "CTest failed." }
}

$dll = Join-Path $buildDir "bin\$Configuration\NppMarkdownFeatures.dll"
if (-not (Test-Path $dll)) {
    $dll = Join-Path $buildDir 'NppMarkdownFeatures.dll'
}
if (-not (Test-Path $dll)) {
    throw "Plugin DLL not found: $dll"
}

Write-Host "Built: $dll"
