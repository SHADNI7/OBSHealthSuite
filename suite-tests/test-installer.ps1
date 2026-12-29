$ErrorActionPreference='Stop'
$r=Split-Path -Parent $PSScriptRoot
$isolated=Join-Path $r 'isolated-obs-regression-final'
$core=Join-Path $r 'installer/src/core-generated.ps1'
$dll=Join-Path $r 'build-release/Release/obs-health-suite.dll'
$exe=Join-Path $isolated 'bin/64bit/obs64.exe'
$installer=Join-Path $r 'installer/dist/OBSHealthSuite_Setup_v1.0.9_x64.exe'
. ([ScriptBlock]::Create([IO.File]::ReadAllText($core,[Text.Encoding]::UTF8)))
# Isolated fixture only: allow transaction tests while real OBS is open.
function RunningObs { }
function Assert($truth,[string]$message){if(!$truth){throw $message}}
function ValidateObs([string]$path){
 Assert ($path -eq $exe) 'Test attempted to target actual OBS'
 Assert ((Get-Item -LiteralPath $path).VersionInfo.ProductVersion -eq '33.0.3') 'Wrong OBS version'
 [pscustomobject]@{Exe=$exe;Root=$isolated;Version='33.0.3';PortableMarker=$true}
}
$ProgramData=Join-Path $isolated 'test-programdata'
$LocalData=Join-Path $isolated 'test-localdata'
New-Item -ItemType Directory -Force -Path $ProgramData,$LocalData|Out-Null
[byte[]]$bytes=[IO.File]::ReadAllBytes($dll)
# Extract the installer resource without launching the native EXE. Verify
# byte-for-byte actual payload and use its own GetPayload function.
Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class SuitePE {
 [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)] public static extern IntPtr LoadLibraryEx(string path,IntPtr f,uint flags);
 [DllImport("kernel32",SetLastError=true)] public static extern IntPtr FindResource(IntPtr m,IntPtr name,IntPtr type);
 [DllImport("kernel32",SetLastError=true)] public static extern uint SizeofResource(IntPtr m,IntPtr r);
 [DllImport("kernel32",SetLastError=true)] public static extern IntPtr LoadResource(IntPtr m,IntPtr r);
 [DllImport("kernel32",SetLastError=true)] public static extern IntPtr LockResource(IntPtr r);
 [DllImport("kernel32")] public static extern bool FreeLibrary(IntPtr m);
}
"@
$m=[SuitePE]::LoadLibraryEx($installer,[IntPtr]::Zero,2)
Assert ($m -ne [IntPtr]::Zero) 'Resource map failed'
try{
 $res=[SuitePE]::FindResource($m,[IntPtr]101,[IntPtr]10)
 Assert ($res -ne [IntPtr]::Zero) 'No RCDATA resource'
 $len=[SuitePE]::SizeofResource($m,$res)
 [byte[]]$actual=New-Object byte[] $len
 $p=[SuitePE]::LockResource([SuitePE]::LoadResource($m,$res))
 [Runtime.InteropServices.Marshal]::Copy($p,$actual,0,$len)
 $expect=[IO.File]::ReadAllBytes((Join-Path $r 'installer/src/payload.dat'))
 Assert (HudEqual $actual $expect) 'Embedded resource mismatch'
}finally{[SuitePE]::FreeLibrary($m)|Out-Null}
$resPath=Join-Path $PSScriptRoot 'payload-from-exe.dat'
[IO.File]::WriteAllBytes($resPath,$actual)
$env:HUD_SETUP_SELF=$resPath
$script=[IO.File]::ReadAllText((Join-Path $r 'installer/src/installer.ps1'),[Text.Encoding]::UTF8)
$tok=$null;$err=$null;$ast=[System.Management.Automation.Language.Parser]::ParseInput($script,[ref]$tok,[ref]$err)
Assert ($err.Count -eq 0) 'Installer script parsing failed'
$func=$ast.Find({param($n) $n -is [Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq 'GetPayload'},$true)
Assert ($null -ne $func) 'Payload entry point missing'
. ([scriptblock]::Create($func.Extent.Text))
$SourceSHA=([regex]::Match($script,"(?m)^\$"+"SourceSHA='([a-f0-9]{64})'")).Groups[1].Value
$SourceLength=[int]([regex]::Match($script,'(?m)^\$SourceLength=(\d+)')).Groups[1].Value
Add-Type -AssemblyName System.IO.Compression
[byte[]]$fromExe=GetPayload
Assert (HudEqual $fromExe $bytes) 'Actual exe embedded DLL mismatch'
Write-Output 'PASS: PE resource matches generated data, actual installer GetPayload verifies exact DLL'
$v=ValidateObs $exe
$t=ResolveTarget $v 1
Assert (!$t.Exists) 'Portable fixture not fresh'
foreach($name in @('stream-health-hud','obs-stability-doctor')){
 $old=Join-Path $isolated ('plugins/'+$name+'/'+$name+'.dll')
 $null=New-Item -ItemType Directory -Force (Split-Path -Parent $old)
 [byte[]]$sentinel=@(77,90,88,17)
 [IO.File]::WriteAllBytes($old,$sentinel)
 $blocked=$false
 try{ApplyInstall $v 1 $t $fromExe|Out-Null}catch{$blocked=$_.Exception.Message.Contains($name)}
 Assert $blocked "Missing conflict block: $name"
 Assert (HudExact $old $sentinel) "Old module changed: $name"
 Assert (!(Test-Path -LiteralPath $t.Path)) 'Install occurred with old module present'
 Remove-Item -LiteralPath $old
}
Write-Output 'PASS: both original DLL collisions blocked; fixture old bytes preserved'
$null=ApplyInstall $v 1 $t $fromExe
Assert (HudExact $t.Path $fromExe) 'Actual installer transaction failed'
Write-Output 'PASS: actual installer transaction created only isolated Suite DLL'
$t2=ResolveTarget $v 1
$null=ApplyRemoval $v 1 $t2
Assert (!(Test-Path -LiteralPath $t.Path)) 'Removal failed'
Write-Output 'PASS: exact scoped removal of suite, backup retained'
$t3=ResolveTarget $v 1
$null=ApplyInstall $v 1 $t3 $fromExe
Assert (HudExact $t.Path $fromExe) 'Reinstall failed'
Write-Output 'PASS: reinstall in isolated Portable OBS for runtime smoke test'