param(
    [Parameter(Mandatory=$true)][string]$RomPath,
    [Parameter(Mandatory=$true)][string]$ImagePath,
    [ValidateRange(1,8)][int]$Scale = 8,
    [ValidateRange(0,36000)][int]$CaptureFrame = 720,
    [string]$PackageArchive,
    [switch]$SetupOnly
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$exe = Join-Path $root 'Oxygen/sonic3air/bin/Release_x64/Sonic3AIR.exe'
if (!(Test-Path $exe)) { throw 'Run build-windows.ps1 first.' }
$rom = (Resolve-Path -LiteralPath $RomPath).Path
$image = (Resolve-Path -LiteralPath $ImagePath).Path
if ((Get-Item -LiteralPath $rom).Length -ne 4194304) { throw 'Provide a compatible combined 4 MB ROM.' }
$storage = Join-Path $root 'hd-proof-runtime'
New-Item -ItemType Directory -Force $storage | Out-Null
$zip = Join-Path $storage 'sonic3air-26.03.28-x64.zip'
if ($PackageArchive) { Copy-Item -LiteralPath $PackageArchive -Destination $zip -Force }
if (!(Test-Path $zip)) {
    Invoke-WebRequest 'https://github.com/Eukaryot/sonic3air/releases/download/v26.03.28.0-stable/sonic3air_game_64bit.zip' -OutFile $zip
}
if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne '857F8608CF9AD930280DCD0FFD3EBD02A937180A37C78901C9ADAD882EAEFBF7') { throw 'Runtime package checksum mismatch.' }
$run = Join-Path $storage ("scale-{0}-{1}" -f $Scale, [Guid]::NewGuid().ToString('N').Substring(0,8))
Expand-Archive -LiteralPath $zip -DestinationPath $run
$game = Join-Path $run 'sonic3air_game'
Copy-Item $exe (Join-Path $game 'Sonic3AIR.exe') -Force
Copy-Item (Join-Path $root 'Oxygen/sonic3air/bin/Release_x64/discord_game_sdk.dll') $game -Force
New-Item -ItemType Directory -Force (Join-Path $game 'savedata'),(Join-Path $game 'hd-proof') | Out-Null
Copy-Item -LiteralPath $image -Destination (Join-Path $game 'hd-proof/jungle-v2.png')
Copy-Item (Join-Path $root 'Oxygen/sonic3air/scripts') $game -Recurse
@{
    Identifier='S3AIR'; ShortName='Sonic 3 A.I.R. HD proof'; Rom=$rom
    RomCheck='size=0x400000, checksum=0x344983ffcfeff8cb'
    RomInfos=@{S3K_Steam=@{SteamGameName='Sonic 3 & Knuckles'; SteamRomName='Sonic_Knuckles_wSonic3.bin'; Overwrites='0x2001f0:0x4a'}}
    Scripts=@{MainScriptName='main.lemon'}
    DataPackages=@{'enginedata.bin'=@{Required=$true}; 'gamedata.bin'=@{Required=$true}; 'audiodata.bin'=@{Required=$true}}
} | ConvertTo-Json -Depth 6 | Set-Content (Join-Path $game 'oxygenproject.json') -Encoding UTF8
# Current source resources override the pinned release's bootstrap packages.
Copy-Item (Join-Path $root 'Oxygen/oxygenengine/data/*') (Join-Path $game 'data') -Force -Recurse
foreach ($part in @('binary','font','images','rawdata','sprites','metadata.json')) {
    $source = Join-Path $root "Oxygen/sonic3air/data/$part"
    if (!(Test-Path $source)) { throw "Missing source resource: $source. Use a full checkout or include this directory in sparse checkout." }
    Copy-Item $source (Join-Path $game 'data') -Force -Recurse
}
$audioSource = Join-Path $root 'Oxygen/sonic3air/data/audio/original'
if (!(Test-Path $audioSource)) { throw 'Missing original audio source resources.' }
New-Item -ItemType Directory -Force (Join-Path $game 'data/audio') | Out-Null
Copy-Item $audioSource (Join-Path $game 'data/audio') -Force -Recurse
$config = @{
    RomPath=$rom; ScriptsDir=(Join-Path $root 'Oxygen/sonic3air/scripts'); RenderMethod='opengl-full'
    WindowSize='1200 x 672'; GameScreen='400 x 224'; HdRenderScale=$Scale
    HdProofImage=$true; HdProofCaptureFrame=$CaptureFrame; Filtering=0; BackgroundBlur=0
    DevMode=@{Enabled=$true; LoadLevel='0x0000'; UseCharacters=1; EnforceDebugMode=0; SkipExitConfirmation=1}
    GameRecording=@{EnablePlayback=0}
}
$config | ConvertTo-Json -Depth 5 | Set-Content (Join-Path $game 'config.json') -Encoding UTF8
@{
    scale=$Scale; capture_frame=$CaptureFrame; logical_size=@(400,224)
    source_image_sha256=(Get-FileHash -LiteralPath $image -Algorithm SHA256).Hash
    executable_sha256=(Get-FileHash $exe -Algorithm SHA256).Hash
    purpose='Artwork rendering review only; no terrain replacement or authored collision'
} | ConvertTo-Json | Set-Content (Join-Path $game 'hd-proof/run.json') -Encoding UTF8
Write-Host "Proof directory: $game"
if (!$SetupOnly) {
    $process = Start-Process -FilePath (Join-Path $game 'Sonic3AIR.exe') -WorkingDirectory $game -WindowStyle Normal -PassThru
    if ($CaptureFrame -gt 0) {
        if (!$process.WaitForExit(180000)) { throw "Proof did not exit within 180 seconds. Inspect $game/savedata/logfile.txt and close its window." }
        if (!(Test-Path (Join-Path $game 'hd-proof/final.png'))) { throw "No final capture. Inspect $game/savedata/logfile.txt" }
    }
}
Write-Output $game
