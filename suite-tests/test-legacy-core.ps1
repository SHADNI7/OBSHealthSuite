$ErrorActionPreference='Stop'
$r=Split-Path -Parent $PSScriptRoot
$o=Join-Path $r 'isolated-obs-rollback'
$exe=Join-Path $o 'bin/64bit/obs64.exe'
$ProgramData=Join-Path $o 'test-programdata';$LocalData=Join-Path $o 'test-localdata'
. ([ScriptBlock]::Create([IO.File]::ReadAllText((Join-Path $r 'installer/src/core-generated.ps1'),[Text.Encoding]::UTF8)))
function Assert($truth,[string]$message){if(!$truth){throw $message}}
function ValidateObs([string]$path){
 Assert ($path -eq $exe) 'Refusing non-fixture'
 [pscustomobject]@{Exe=$exe;Root=$o;Version='33.0.3';PortableMarker=$true}
}
$test=[pscustomobject]@{Running=$false;Calls=0}
function RunningObs {if($test.Running){return [pscustomobject]@{ProcessName='obs64'}}}
$v=ValidateObs $exe;$snapshot=@(SuiteFindOriginalPlugins $o 1)
Assert ($snapshot.Count -eq 2 -and @($snapshot|Where-Object {!$_.Known}).Count -eq 0) 'Exact original recognition failed'
$before=@($snapshot|ForEach-Object {$_.SHA})
$test.Running=$true;$blocked=$false
try{SuiteApplyOldRemoval $v 1 $snapshot|Out-Null}catch{$blocked=$true}
Assert $blocked 'Running OBS not blocked'
$test.Running=$false
Assert (SuiteSameOriginals $snapshot @(SuiteFindOriginalPlugins $o 1)) 'Running check mutated files'
function SuiteMoveLegacy([string]$source,[string]$destination){
 $test.Calls++;if($test.Calls -eq 2){throw 'Injected second move failure'}
 [IO.File]::Move($source,$destination)
}
$blocked=$false
try{SuiteApplyOldRemoval $v 1 $snapshot|Out-Null}catch{$blocked=$_.Exception.Message.Contains('Injected second move failure')}
Assert ($blocked -and $test.Calls -eq 2) 'Rollback test not reached'
Assert (SuiteSameOriginals $snapshot @(SuiteFindOriginalPlugins $o 1)) 'Rollback did not restore both exact files'
Write-Output 'PASS known old hashes, OBS-running block, second-move failure rollback restored both'
# Unknown bytes at an exact name are not removed automatically.
$unknown=Join-Path $o 'plugins/stream-health-hud.dll'
[IO.File]::WriteAllBytes($unknown,[byte[]]@(1,2,3,4))
try{
 $mixed=@(SuiteFindOriginalPlugins $o 1);Assert ($mixed.Count -eq 3 -and @($mixed|Where-Object {!$_.Known}).Count -eq 1) 'Unknown module not detected'
 $blocked=$false;try{SuiteApplyOldRemoval $v 1 $mixed|Out-Null}catch{$blocked=$true}
 Assert ($blocked -and (SuiteSameOriginals $mixed @(SuiteFindOriginalPlugins $o 1))) 'Unknown conflict mutated files'
}finally{if([IO.File]::ReadAllBytes($unknown).Length -eq 4){Remove-Item -LiteralPath $unknown}}
Assert ([IO.File]::ReadAllText((Join-Path $o 'obs-plugins/64bit/unrelated.dll')) -eq 'DO NOT TOUCH') 'Unrelated DLL mutated'
Assert ([IO.File]::ReadAllText((Join-Path $o 'config/obs-studio/plugin_config/stream-health-hud/settings.json')) -eq '{"keep":true}') 'Plugin config mutated'
Assert ([IO.File]::ReadAllText((Join-Path $o 'config/obs-studio/basic/scenes/keep.json')) -eq '{"scenes":["keep"]}') 'Scene mutated'
Write-Output 'PASS unknown hashes fail closed; unrelated DLL, plugin settings, scenes untouched'