# Runs every check and prints one JSON summary: tools\check.ps1 [-Preset dev|debug|release] [-Window]
# -Window also opens the game window for a few seconds to test resizing and closing.
param([ValidateSet('dev', 'debug', 'release')][string]$Preset = 'dev', [switch]$Window)
Set-Location (Split-Path $PSScriptRoot)
$began = Get-Date
$root = if (Test-Path .git -PathType Leaf) { "C:\b\ssg-$(Split-Path -Leaf (Get-Location))" } else { "C:\b\ssg" }  # as in dev.ps1
$out = "$root\check-$Preset"
New-Item -ItemType Directory -Force $out | Out-Null
$summary = [ordered]@{ ok = $true; preset = $Preset }

$build = & powershell -NoProfile -ExecutionPolicy Bypass -File tools\dev.ps1 -Preset $Preset
if ($LASTEXITCODE) {
    $summary.ok = $false
    $summary.build = @($build | Where-Object { $_ -match 'error|FAILED' } | Select-Object -First 20 | ForEach-Object { "$_" })
    $summary | ConvertTo-Json -Depth 5
    exit 1
}

# Everything here is independent, so it runs at the same time. The restart test comes after, since it builds.
$bin = "$root\$Preset\bin"
$parts = [ordered]@{
    scenarios = @("$bin\headless.exe", '--run all')
    workers_1 = @("$bin\headless.exe", '--run all --workers 1')
    documents = @('python', '-X utf8 tools/check_docs.py')
}
foreach ($file in Get-ChildItem tests\test_*.cpp) { $parts["unit_$($file.BaseName.Substring(5))"] = @("$bin\tests.exe", "-sf=*$($file.Name)") }  # one process for each file of tests
if ($Preset -eq 'dev') { $parts.graphics = @('python', '-X utf8 tools/test_graphics.py'); $parts.flight_replay = @('python', '-X utf8 tools/test_flight_replay.py') }
function Start-Part($name, $program, $arguments) {
    $p = @{ FilePath = $program; PassThru = $true; NoNewWindow = $true; RedirectStandardOutput = "$out\$name.txt"; RedirectStandardError = "$out\$name.err.txt" }
    if ($arguments) { $p.ArgumentList = $arguments }
    $process = Start-Process @p
    $null = $process.Handle  # without this, PowerShell forgets the exit code
    $process
}
function Read-Part($name, $process) {
    if (-not $process.WaitForExit(120000)) { $process.Kill(); $code = 'timeout' } else { $code = $process.ExitCode }
    if ($code -eq 0) { return 'passed' }
    $script:summary.ok = $false
    $lines = @(Get-Content "$out\$name.txt", "$out\$name.err.txt" -Encoding utf8 | Where-Object { $_ -cmatch 'FAIL|ERROR|Error|values:|"message"' } | Select-Object -First 15 | ForEach-Object { "$_" })
    return @{ code = $code; lines = $lines; file = "$out\$name.txt" }
}
$running = [ordered]@{}
foreach ($name in $parts.Keys) { $running[$name] = Start-Part $name $parts[$name][0] $parts[$name][1] }
foreach ($name in $running.Keys) { $summary[$name] = Read-Part $name $running[$name] }

# The same scenarios must end in the same state whatever the number of workers.
$hashes = foreach ($name in 'scenarios', 'workers_1') { (Get-Content "$out\$name.txt" | Where-Object { $_ -match '"hash"' }) -join '' }
$summary.determinism = if ($hashes[0] -and $hashes[0] -eq $hashes[1]) { 'passed' } else { $summary.ok = $false; 'the hashes differ between 12 workers and 1' }

if ($Preset -eq 'dev') { $summary.claude = Read-Part 'claude' (Start-Part 'claude' 'python' '-X utf8 tools/mcp/test_server.py') }
# So that a renamed folder or file cannot make tests disappear unnoticed.
$all = [int]((& "$bin\tests.exe" -c | Select-String 'filters: (\d+)').Matches.Groups[1].Value)
$ran = (Get-Content "$out\unit_*.txt" | Select-String 'test cases:\s+(\d+) \|' | ForEach-Object { [int]$_.Matches.Groups[1].Value } | Measure-Object -Sum).Sum
$summary.unit_tests = if ($ran -eq $all) { "$ran run" } else { $summary.ok = $false; "only $ran of $all ran" }
if ($Window) { $summary.window = Read-Part 'window' (Start-Part 'window' 'python' '-X utf8 tools/test_graphics.py --window') }
$summary.seconds = [math]::Round(((Get-Date) - $began).TotalSeconds, 1)
$summary | ConvertTo-Json -Depth 5
if (-not $summary.ok) { exit 1 }
