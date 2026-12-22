# Run once on a new PC: fetches the C++ library manager at a fixed version.
# Libraries themselves are downloaded and built by the first tools\dev.ps1.
$ErrorActionPreference = 'Stop'
$vcpkg = 'C:\dev\vcpkg'
$pin = '0cd8f102740ded67d1f23db399054666f3b95c90'   # also builtin-baseline in vcpkg.json

if (-not (Test-Path "$vcpkg\.git")) { git clone https://github.com/microsoft/vcpkg $vcpkg }
if ((git -C $vcpkg rev-parse HEAD) -ne $pin) { git -C $vcpkg checkout --quiet $pin }
if ($LASTEXITCODE -ne 0) { throw "vcpkg could not be set to version $pin" }
if (-not (Test-Path "$vcpkg\vcpkg.exe")) { & "$vcpkg\bootstrap-vcpkg.bat" -disableMetrics }
Write-Output "Ready. Next: tools\dev.ps1"
