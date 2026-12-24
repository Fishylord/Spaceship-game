# Everything that has to pass before a branch is merged: checks in dev (with the game window), release and debug, then the frame times.
#   tools\check_all.ps1        about six minutes. Results: runs\logs\check_all.txt, details beside it.
# Change no source while it runs, since it builds. It opens the game window for a few seconds, on the second monitor.
Set-Location (Split-Path $PSScriptRoot)
New-Item -ItemType Directory -Force runs\logs | Out-Null
$out = 'runs\logs\check_all.txt'
Set-Content $out "$(git rev-parse --short HEAD) $(Get-Date -Format s)" -Encoding utf8
$bad = 0
function Step($name, $file, $arguments) {
    $began = Get-Date
    $log = "runs\logs\check_$name.txt"
    $p = Start-Process $file $arguments -NoNewWindow -PassThru -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    $null = $p.Handle; $p.WaitForExit()
    $line = "$name exit $($p.ExitCode), $([int]((Get-Date) - $began).TotalSeconds) s, $log"
    Add-Content $script:out $line -Encoding utf8; $line
    if ($p.ExitCode) { ++$script:bad }
}
foreach ($preset in 'dev', 'release', 'debug') { Step $preset 'powershell' "-NoProfile -ExecutionPolicy Bypass -File tools\check.ps1 -Preset $preset$(if ($preset -eq 'dev') { ' -Window' })" }
Step 'bench' 'python' '-X utf8 tools/bench.py --size 2560x1440'
Add-Content $out "done, $bad failed" -Encoding utf8
"done, $bad failed"
exit $bad
