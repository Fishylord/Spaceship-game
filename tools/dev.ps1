# Builds the game: tools\dev.ps1 [-Preset dev|debug|release] [-Target game|headless|tests]
param([ValidateSet('dev', 'debug', 'release')][string]$Preset = 'dev', [string]$Target = '')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
$vcvars = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path 'C:\dev\vcpkg\vcpkg.exe')) { throw 'Run tools\bootstrap.ps1 first.' }

# Asking Visual Studio for its settings takes seconds, so the answer is kept until Build Tools changes.
$cache = 'C:\b\ssg\env.txt'
if (-not (Test-Path $cache) -or (Get-Item $cache).LastWriteTime -lt (Get-Item $vcvars).LastWriteTime) {
    New-Item -ItemType Directory -Force (Split-Path $cache) | Out-Null
    cmd /c "`"$vcvars`" >nul && set" | Where-Object { $_ -match '^(PATH|INCLUDE|LIB|LIBPATH|VCINSTALLDIR|VCToolsInstallDir|WindowsSdkDir|WindowsSDKVersion|UCRTVersion|UniversalCRTSdkDir)=' } | Set-Content $cache -Encoding utf8
}
foreach ($line in Get-Content $cache -Encoding utf8) { $name, $value = $line -split '=', 2; Set-Item "env:$name" $value }
$env:VCPKG_ROOT = 'C:\dev\vcpkg'
$env:VCPKG_DEFAULT_BINARY_CACHE = 'C:\dev\vcpkg-cache'
New-Item -ItemType Directory -Force $env:VCPKG_DEFAULT_BINARY_CACHE | Out-Null

# A second working copy of the project (git worktree) builds in a folder of its own.
$build = if (Test-Path .git -PathType Leaf) { "C:\b\ssg-$(Split-Path -Leaf (Get-Location))\$Preset" } else { "C:\b\ssg\$Preset" }
if (-not (Test-Path "$build\build.ninja")) { cmake --preset $Preset -B $build; if ($LASTEXITCODE) { exit $LASTEXITCODE } }
if ($Target) { cmake --build $build --target $Target } else { cmake --build $build }
exit $LASTEXITCODE
