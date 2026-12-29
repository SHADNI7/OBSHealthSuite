param([Parameter(Mandatory=$true)][string]$Dll,[string]$OutputZip=(Join-Path $PSScriptRoot '../dist/OBS-Health-Suite-v1.0.6-Windows-x64.zip'))
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
Add-Type -AssemblyName System.IO.Compression
$u=[Text.UTF8Encoding]::new($false)
$bytes=[IO.File]::ReadAllBytes($Dll)
$sha=(Get-FileHash -LiteralPath $Dll -Algorithm SHA256).Hash.ToLowerInvariant()
$len=$bytes.Length
if($sha -ne '9d32d5d0ee593a7e0947002a0f3e5333d1ed65005e46016ff0f7539916aab7d5'){throw 'Expected exact public distribution OBS Health Suite plugin 1.0.6 bytes'}
if($len -lt 100000 -or $len -gt 8388608){throw 'Invalid native DLL size'}
$core=[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'core.ps1'),[Text.Encoding]::UTF8).Replace('__DLL_SHA256__',$sha).Replace('__DLL_LENGTH__',[string]$len)
$gui=[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'gui-template.ps1'),[Text.Encoding]::UTF8)
foreach($marker in @('#--CORE-INSERT--','__LOGO_B64__','__ICO_B64__')){if(([regex]::Matches($gui,[regex]::Escape($marker))).Count -ne 1){throw 'Invalid template'}}
$script=$gui.Replace('#--CORE-INSERT--',$core.TrimEnd()).Replace('__LOGO_B64__',[Convert]::ToBase64String([IO.File]::ReadAllBytes((Join-Path $PSScriptRoot 'OBSHealthSuite_Logo.png')))).Replace('__ICO_B64__',[Convert]::ToBase64String([IO.File]::ReadAllBytes((Join-Path $PSScriptRoot 'OBSHealthSuite.ico'))))
if(Test-Path -LiteralPath $OutputZip){throw 'Use a fresh output zip'}
$z=[IO.Compression.ZipFile]::Open($OutputZip,[IO.Compression.ZipArchiveMode]::Create)
try{
 [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($z,$Dll,'obs-health-suite/obs-health-suite.dll',[IO.Compression.CompressionLevel]::Optimal)|Out-Null
 [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($z,(Join-Path $PSScriptRoot '../../plugin-source/LICENSE'),'LICENSE',[IO.Compression.CompressionLevel]::Optimal)|Out-Null
}finally{$z.Dispose()}
$zipBytes=[IO.File]::ReadAllBytes($OutputZip);$b64=[Convert]::ToBase64String($zipBytes)
$script=$script.Replace('__ZIP_SHA256__',(Get-FileHash -LiteralPath $OutputZip -Algorithm SHA256).Hash.ToLowerInvariant()).Replace('__ZIP_LENGTH__',[string]$zipBytes.Length)
$tokens=$null;$errors=$null;[System.Management.Automation.Language.Parser]::ParseInput($script,[ref]$tokens,[ref]$errors)|Out-Null
if($errors.Count){$errors|Format-List;throw 'Installer script syntax invalid'}
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'installer.ps1'),$script.Replace("`r`n","`n"),$u)
$payload=('#--HUD-PS-BEGIN--'+"`n"+$script.Replace("`r`n","`n").TrimEnd()+"`n#--HUD-PS-END--`n#--HUD-PAYLOAD-BEGIN--`n"+([regex]::Replace($b64,'.{1,120}',('$0'+"`n")))+"#--HUD-PAYLOAD-END--`n")
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'payload.dat'),$payload,$u)
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'core-generated.ps1'),$core,$u)
[pscustomobject]@{dll_sha256=$sha;dll_length=$len;zip_sha256=(Get-FileHash -LiteralPath $OutputZip -Algorithm SHA256).Hash.ToLowerInvariant();zip_length=$zipBytes.Length}|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $PSScriptRoot '../dist/suite-release-meta.json') -Encoding UTF8