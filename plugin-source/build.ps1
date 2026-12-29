# Use a VS 2022 x64 Native Tools PowerShell. No administrator, installation or OBS launch.
[CmdletBinding()]
param(
    [string]$Sdk = "$PSScriptRoot/sdk",
    [string]$Bin = "$env:ProgramFiles/obs-studio/bin/64bit",
    [string]$BuildDir = "$PSScriptRoot/build-doctor",
    [switch]$UseExistingSdk,
    [switch]$SkipTests,
    [switch]$RunTests
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$obsSha = 'b0eff217a972e1dd9951ce24d66595c723dde847461b16de07eb33d75ec34659'
$qtSha = '78cd7a138464bb6edcdd3b85fcd63a5a7c69e369629963f3bc395bab74fb3f47'
$obsUri = 'https://github.com/obsproject/obs-studio/archive/refs/tags/33.0.3.tar.gz'
$qtUri = 'https://github.com/obsproject/obs-deps/releases/download/2026-10-23/windows-deps-qt6-2026-10-23-x64.zip'
function Invoke-Checked {
    param([string]$Command, [string[]]$Arguments)
    & $Command @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Command failed (exit $LASTEXITCODE)" }
}
function Assert-Hash([string]$Path,[string]$Hash) {
    if ((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ine $Hash) { throw "SHA256 mismatch: $Path" }
}
foreach ($cmd in @('cmake.exe','dumpbin.exe','lib.exe','curl.exe','tar.exe')) {
    if (!(Get-Command $cmd -ErrorAction SilentlyContinue)) { throw "Required build tool not found: $cmd. Open VS 2022 x64 Native Tools PowerShell." }
}
$Sdk = [IO.Path]::GetFullPath($Sdk)
$Bin = [IO.Path]::GetFullPath($Bin)
$BuildDir = [IO.Path]::GetFullPath($BuildDir)
$obsRoot = [IO.Path]::GetFullPath((Join-Path $Bin '../..')).TrimEnd('\','/')
function Test-Inside([string]$Path,[string]$Root) {
    $Path -ieq $Root -or $Path.StartsWith($Root + [IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)
}
if ($BuildDir -ieq $Sdk -or (Test-Inside $BuildDir $obsRoot)) { throw 'Use an isolated build directory outside the OBS installation.' }
if (!$UseExistingSdk -and (Test-Inside $Sdk $obsRoot)) { throw 'Do not write a downloaded SDK into the OBS installation.' }
foreach ($name in @('obs64.exe','obs.dll','obs-frontend-api.dll')) {
    $file = Join-Path $Bin $name
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing installed OBS input: $file" }
    $headers = & dumpbin.exe /nologo /headers $file
    if ($LASTEXITCODE -ne 0 -or !($headers -match '8664 machine \(x64\)')) { throw "Not a verified Windows x64 OBS input: $file" }
}
$obsVersion = (Get-Item -LiteralPath (Join-Path $Bin 'obs64.exe')).VersionInfo.ProductVersion
if ($obsVersion -notmatch '^33\.0\.3(?:\D|$)') { throw "Expected OBS 33.0.3, actual executable product version: $obsVersion" }
New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null
if (!$UseExistingSdk) {
    New-Item -ItemType Directory -Force -Path $Sdk | Out-Null
    $marker = Join-Path $Sdk 'doctor-sdk-33.0.3.verified.txt'
    if (!(Test-Path -LiteralPath $marker -PathType Leaf)) {
        if ((Test-Path -LiteralPath (Join-Path $Sdk 'obs')) -or (Test-Path -LiteralPath (Join-Path $Sdk 'qt'))) {
            throw 'SDK has unverified existing content. Use a new directory, or explicitly pass -UseExistingSdk for a known exact SDK.'
        }
        $obsArchive = Join-Path $Sdk 'obs-33.0.3.tar.gz'
        $qtArchive = Join-Path $Sdk 'windows-deps-qt6-2026-10-23-x64.zip'
        Invoke-Checked 'curl.exe' @('--fail','--location','--silent','--show-error',$obsUri,'--output',$obsArchive)
        Assert-Hash $obsArchive $obsSha
        Invoke-Checked 'curl.exe' @('--fail','--location','--silent','--show-error',$qtUri,'--output',$qtArchive)
        Assert-Hash $qtArchive $qtSha
        New-Item -ItemType Directory -Path (Join-Path $Sdk 'obs'),(Join-Path $Sdk 'qt') | Out-Null
        Invoke-Checked 'tar.exe' @('-xf',$obsArchive,'--strip-components=1','-C',(Join-Path $Sdk 'obs'),'obs-studio-33.0.3/libobs','obs-studio-33.0.3/frontend/api')

        Invoke-Checked 'tar.exe' @('-xf',$qtArchive,'-C',(Join-Path $Sdk 'qt'))
        @("OBS $obsSha","Qt $qtSha") | Set-Content -LiteralPath $marker -Encoding ascii
    } else {
        Assert-Hash (Join-Path $Sdk 'obs-33.0.3.tar.gz') $obsSha
        Assert-Hash (Join-Path $Sdk 'windows-deps-qt6-2026-10-23-x64.zip') $qtSha
    }
}
foreach ($relative in @('obs/libobs/obs.h','obs/frontend/api/obs-frontend-api.h','qt/include/QtCore/qtcoreversion.h','qt/lib/Qt6Core.lib','qt/lib/Qt6Gui.lib','qt/lib/Qt6Widgets.lib')) {
    if (!(Test-Path -LiteralPath (Join-Path $Sdk $relative) -PathType Leaf)) { throw "Missing expected SDK component: $relative" }
}
if (!(Select-String -LiteralPath (Join-Path $Sdk 'qt/include/QtCore/qtcoreversion.h') -Pattern 'QTCORE_VERSION_STR "6\.11\.1"' -Quiet)) { throw 'Expected Qt 6.11.1 headers.' }
$obsHeader = Join-Path $Sdk 'obs/libobs/obs-config.h'
foreach ($expected in @('LIBOBS_API_MAJOR_VER\s+33\b','LIBOBS_API_MINOR_VER\s+0\b','LIBOBS_API_PATCH_VER\s+3\b')) {
    if (!(Select-String -LiteralPath $obsHeader -Pattern $expected -Quiet)) { throw 'Expected OBS 33.0.3 API headers.' }
}

# All newly generated files go in the isolated build directory. Existing OBS/SDK remain read-only.
$imports = Join-Path $BuildDir 'imports'
New-Item -ItemType Directory -Force -Path $imports | Out-Null
@('#pragma once','#define OBS_RELEASE_CANDIDATE 0','#define OBS_BETA 0') | Set-Content -LiteralPath (Join-Path $imports 'obsconfig.h') -Encoding ascii
foreach ($name in @('obs','obs-frontend-api')) {
    $output = & dumpbin.exe /nologo /exports (Join-Path $Bin "$name.dll")
    if ($LASTEXITCODE -ne 0) { throw "dumpbin failed: $name" }
    $exports = @($output | ForEach-Object {
        if ($_ -match '^\s*\d+\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]+\s+(\S+)') { $Matches[1] }
    })
    $required = if ($name -eq 'obs') { 'obs_get_version' } else { 'obs_frontend_get_current_scene' }
    if ($exports.Count -lt 50 -or $required -notin $exports) { throw "Unexpected export table: $name" }
    $def = Join-Path $imports "$name.def"
    @("LIBRARY $name.dll",'EXPORTS') + $exports | Set-Content -LiteralPath $def -Encoding ascii
    Invoke-Checked 'lib.exe' @('/nologo','/machine:x64',"/def:$def","/out:$(Join-Path $imports "$name.lib")")
}
$testFlag = if ($SkipTests) { 'OFF' } else { 'ON' }
Invoke-Checked 'cmake.exe' @('-S',$PSScriptRoot,'-B',$BuildDir,'-G','Visual Studio 17 2022','-A','x64',"-DDOCTOR_SDK:PATH=$Sdk","-DDOCTOR_IMPORT_DIR:PATH=$imports","-DDOCTOR_BUILD_TESTS:BOOL=$testFlag","-DCMAKE_INSTALL_PREFIX:PATH=$(Join-Path $BuildDir 'stage')")
Invoke-Checked 'cmake.exe' @('--build',$BuildDir,'--config','Release')
Invoke-Checked 'cmake.exe' @('--install',$BuildDir,'--config','Release','--prefix',(Join-Path $BuildDir 'stage'))
if ($RunTests -and !$SkipTests) {
    # Temporary environment only for test child processes; not the shell profile or OBS.
    $oldPath = $env:PATH
    $oldPlatform = $env:QT_QPA_PLATFORM_PLUGIN_PATH
    try {
        $env:PATH = "$(Join-Path $Sdk 'qt/bin');$Bin;$oldPath"
        $env:QT_QPA_PLATFORM_PLUGIN_PATH = Join-Path $Sdk 'qt/plugins/platforms'
        Invoke-Checked 'ctest.exe' @('--test-dir',$BuildDir,'-C','Release','--output-on-failure')
    } finally {
        $env:PATH = $oldPath
        $env:QT_QPA_PLATFORM_PLUGIN_PATH = $oldPlatform
    }
}
Write-Host "Built staged files: $(Join-Path $BuildDir 'stage/obs-health-suite')"
Write-Host 'No running OBS, live plugin, scene collection or profile was modified.'
