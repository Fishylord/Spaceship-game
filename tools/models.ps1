# Builds the ship models with Blender, several at once: tools\models.ps1 [ship ...]. Without names: all of them.
param([Parameter(ValueFromRemainingArguments)][string[]]$Ships)
$ErrorActionPreference = 'Stop'
$folder = Join-Path (Split-Path $PSScriptRoot) 'tools\blender'
$blender = 'C:\b\ssg\tools\blender\blender.exe'
if (-not (Test-Path $blender)) { throw "Blender is missing: unpack the portable version named in tools\blender\version.txt to C:\b\ssg\tools\blender." }
if (-not $Ships) { $Ships = Get-ChildItem (Join-Path (Split-Path $PSScriptRoot) 'data\ships') -Directory | Where-Object { Test-Path "$($_.FullName)\*" -Include model.py, source.* } | ForEach-Object Name }
$logs = Join-Path $env:TEMP 'ssg_models'
New-Item -ItemType Directory -Force $logs | Out-Null
$running = foreach ($s in $Ships) {
    $a = "--background --factory-startup --python-exit-code 1 --python `"$folder\build.py`" -- $s"
    $process = Start-Process $blender $a -PassThru -WindowStyle Hidden -RedirectStandardOutput "$logs\$s.txt" -RedirectStandardError "$logs\$s.err.txt"
    $null = $process.Handle  # else the exit code is lost
    [pscustomobject]@{ Ship = $s; Process = $process }
}
$bad = 0
foreach ($r in $running) {
    $r.Process.WaitForExit()
    Get-Content "$logs\$($r.Ship).txt" | Where-Object { $_ -match '^(model|  )' }
    if ($r.Process.ExitCode) { ++$bad; Get-Content "$logs\$($r.Ship).err.txt", "$logs\$($r.Ship).txt" -Tail 12 }
}
exit $bad
