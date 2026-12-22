# Adds a ship from a 3D model made elsewhere, ready to fly:
#   tools\add_ship.ps1 -Model C:\models\shuttle.glb -Id lambda_shuttle -LengthM 20 -Name "Lambda shuttle"
# Reads .glb, .fbx, .obj, .stl and .ply. The nose comes out at the wrong end? Run it again with -Turn 180 (or 90, 270).
# Everything goes into data\ships\<Id>. Delete that folder and the ship is gone; copy it and someone else has the ship.
param(
    [string]$Model,
    [Parameter(Mandatory)][ValidatePattern('^[a-z][a-z0-9_]{1,30}$')][string]$Id,
    [double]$LengthM,
    [string]$Name,
    [Nullable[double]]$Turn
)
$ErrorActionPreference = 'Stop'
$folder = Join-Path (Split-Path $PSScriptRoot) "data\ships\$Id"
$how = Join-Path $folder 'import.json'
$utf8 = New-Object Text.UTF8Encoding $false
if (Test-Path $folder) {
    if (-not (Test-Path $how)) { throw "There already is a ship called $Id, and it was not added with this tool. Choose another -Id." }
    $old = Get-Content $how -Raw -Encoding UTF8 | ConvertFrom-Json
    if (-not $LengthM) { $LengthM = $old.length_m }
    if (-not $Name) { $Name = $old.name }
    if ($null -eq $Turn) { $Turn = $old.turn_deg }
} elseif (-not $Model) { throw 'Name the file with -Model.' }
if ($LengthM -le 0) { throw 'Say how long the ship is in metres with -LengthM.' }
if (-not $Name) { $Name = $Id -replace '_', ' ' }
if ($Model) {
    if (-not (Test-Path $Model -PathType Leaf)) { throw "There is no file $Model." }
    $kind = [IO.Path]::GetExtension($Model).ToLower()
    if ($kind -notin '.glb', '.fbx', '.obj', '.stl', '.ply') { throw "Files of the kind $kind are not read. Use .glb, .fbx, .obj, .stl or .ply." }
    New-Item -ItemType Directory -Force $folder | Out-Null
    Get-ChildItem $folder -Filter 'source.*' | Remove-Item
    Copy-Item $Model (Join-Path $folder "source$kind")
}
[IO.File]::WriteAllText($how, (([ordered]@{ name = $Name; length_m = $LengthM; turn_deg = $Turn } | ConvertTo-Json) + "`n"), $utf8)
& (Join-Path $PSScriptRoot 'models.ps1') $Id
if ($LASTEXITCODE) { throw "The model could not be built; see above. Its files are in $folder." }
Write-Host "Added $Name. Press F8 in the game to look at it. Its numbers are estimates: change them in layout.json and ship.json in $folder."
