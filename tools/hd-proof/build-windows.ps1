param([switch]$SkipExternals)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
if (!(Test-Path $vswhere)) { throw 'Install Visual Studio 2022 with Desktop development with C++.' }
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$msbuild = Join-Path $vs 'MSBuild/Current/Bin/MSBuild.exe'
function Build([string]$solution, [string]$target, [string]$config = 'Release') {
    & $msbuild (Join-Path $root $solution) "/t:$target" "/p:Configuration=$config" /p:Platform=x64 /p:PlatformToolset=v143 /m:4 /nologo /v:minimal
    if ($LASTEXITCODE -ne 0) { throw "Build failed: $solution / $target" }
}
function CopyFiles([string]$source, [string]$destination) {
    $dest = Join-Path $root $destination
    New-Item -ItemType Directory -Force $dest | Out-Null
    Copy-Item (Join-Path $root $source) $dest -Force
}
if (!$SkipExternals) {
    $savedCL = $env:_CL_
    try {
        $env:_CL_ = '/MT'
        Build 'framework/external/sdl/SDL2/VisualC/SDL.sln' 'SDL2;SDL2main'
        Build 'framework/external/ogg-vorbis/libogg/win32/VS2015/libogg.sln' 'libogg'
        Build 'framework/external/ogg-vorbis/libvorbis/win32/VS2010/vorbis_static.sln' 'libvorbis_static;libvorbisfile;vorbisdec'
        Build 'framework/external/curl/curl/projects/Windows/VC14.30/curl-all.sln' 'libcurl' 'LIB Release - DLL Windows SSPI'
    } finally { $env:_CL_ = $savedCL }
    Build 'framework/external/zlib/_vstudio/zlib.sln' 'zlib;minizip'
    CopyFiles 'framework/external/sdl/SDL2/include/*.h' 'framework/include/sdl'
    CopyFiles 'framework/external/sdl/SDL2/VisualC/x64/Release/*.lib' 'framework/lib/x64/sdl'
    CopyFiles 'framework/external/zlib/zlib/*.h' 'framework/include/zlib'
    CopyFiles 'framework/external/zlib/zlib/contrib/minizip/*.h' 'framework/include/minizip'
    CopyFiles 'framework/external/zlib/lib/Release_x64/zlib.lib' 'framework/lib/x64/zlib'
    CopyFiles 'framework/external/zlib/lib/Release_x64/minizip.lib' 'framework/lib/x64/minizip'
    CopyFiles 'framework/external/ogg-vorbis/libogg/include/ogg/*.h' 'framework/include/ogg'
    CopyFiles 'framework/external/ogg-vorbis/libvorbis/include/vorbis/*.h' 'framework/include/vorbis'
    CopyFiles 'framework/external/ogg-vorbis/libogg/win32/VS2015/x64/Release/*.lib' 'framework/lib/x64/libogg'
    CopyFiles 'framework/external/ogg-vorbis/libvorbis/win32/VS2010/x64/Release/*.lib' 'framework/lib/x64/libvorbis'
    CopyFiles 'framework/external/curl/curl/include/curl/*.h' 'framework/include/curl'
    CopyFiles 'framework/external/curl/curl/build/Win64/VC14.30/LIB Release - DLL Windows SSPI/libcurl.lib' 'framework/lib/x64/curl'
    Build 'framework/external/imgui/_vstudio/imgui.sln' 'imgui'
    CopyFiles 'framework/external/imgui/imgui/*.h' 'framework/include/imgui'
    CopyFiles 'framework/external/imgui/imgui/backends/*.h' 'framework/include/imgui/backends'
    CopyFiles 'framework/external/imgui/lib/Release_x64/imgui.lib' 'framework/lib/x64/imgui'
}
Build 'Oxygen/sonic3air/build/_vstudio/sonic3air.sln' 'sonic3air'
Write-Host 'Built Oxygen/sonic3air/bin/Release_x64/Sonic3AIR.exe'
