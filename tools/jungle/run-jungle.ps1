param(
    [Parameter(Mandatory=$true)][string]$RomPath,
    [Parameter(Mandatory=$true)][string]$ProductionPath,
    [ValidateRange(1,8)][int]$Scale=8,
    [ValidateSet(0,1,2,3)][int]$TestScenario=0,
    [string]$PackageArchive,
    [switch]$SetupOnly
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$production=(Resolve-Path -LiteralPath $ProductionPath).Path
$capture=if ($TestScenario -gt 0) { 1000 } else { 0 }
$arguments=@{RomPath=$RomPath; ImagePath=(Join-Path $production 'jungle-v2.png'); Scale=$Scale; CaptureFrame=$capture; SetupOnly=$true}
if ($PackageArchive) { $arguments.PackageArchive=$PackageArchive }
$game = & (Join-Path $root 'tools/hd-proof/run-proof.ps1') @arguments
if ($game -is [array]) { $game=$game[-1] }
$mod=Join-Path $game 'savedata/mods/jungle-lab'
& python (Join-Path $PSScriptRoot 'prepare-jungle.py') --production $production --output $mod --test $TestScenario | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'Jungle preparation failed. Install NumPy and Pillow and inspect the reported contract mismatch.' }
@{ActiveMods=@('jungle-lab'); UseLegacyLoading=$false} | ConvertTo-Json | Set-Content (Join-Path $game 'savedata/mods/active-mods.json') -Encoding UTF8
$configPath=Join-Path $game 'config.json'
$config=Get-Content -LiteralPath $configPath -Raw | ConvertFrom-Json
$config.HdProofImage=$false
$config.ScriptsDir=Join-Path $game 'scripts'
$config.DevMode.Enabled=$true
$config.DevMode | Add-Member -NotePropertyName DevModeUI -NotePropertyValue @{MainWindowOpen=$false; OpenWindows=@()}
$config | ConvertTo-Json -Depth 6 | Set-Content $configPath -Encoding UTF8
New-Item -ItemType Directory -Force (Join-Path $game 'savedata/output') | Out-Null
$preferences=Join-Path $root 'hd-proof-runtime/jungle-preferences'
if ($TestScenario -eq 0) {
    New-Item -ItemType Directory -Force $preferences | Out-Null
    foreach ($name in @('settings.json','settings_input.json')) {
        $saved=Join-Path $preferences $name
        if (Test-Path $saved) { Copy-Item -LiteralPath $saved -Destination (Join-Path $game "savedata/$name") }
    }
}
Write-Host "Jungle scene: $game"
if (!$SetupOnly) {
    $process=Start-Process -FilePath (Join-Path $game 'Sonic3AIR.exe') -WorkingDirectory $game -WindowStyle Normal -PassThru
    if ($TestScenario -gt 0) {
        if (!$process.WaitForExit(180000)) { throw "Test timed out; inspect $game/savedata/logfile.txt" }
        if (!(Test-Path (Join-Path $game 'savedata/output/jungle-trace.bin'))) { throw "No jungle trace; inspect $game/savedata/logfile.txt" }
    } else {
        $process.WaitForExit()
        foreach ($name in @('settings.json','settings_input.json')) {
            $saved=Join-Path $game "savedata/$name"
            if (Test-Path $saved) { Copy-Item -LiteralPath $saved -Destination (Join-Path $preferences $name) -Force }
        }
    }
}
Write-Output $game
