$ErrorActionPreference='Stop'
$r=Split-Path -Parent $PSScriptRoot;$qaDir=$PSScriptRoot;$o=Join-Path $r 'isolated-obs';$exe=Join-Path $o 'bin/64bit/obs64.exe'
if(-not $exe.StartsWith($o+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){throw 'Invalid fixture'}
$head=[IO.File]::ReadAllText((Join-Path $r 'installer/src/installer.ps1'),[Text.Encoding]::UTF8)
$head=$head.Replace('$state.ObsExe=FindObs',('$state.ObsExe='''+$exe+''''))
$head=$head.Replace('$ProgramData=[System.Environment]::GetFolderPath([System.Environment+SpecialFolder]::CommonApplicationData)',('$ProgramData='''+(Join-Path $o 'test-programdata')+''''))
$head=$head.Replace('$LocalData=[System.Environment]::GetFolderPath([System.Environment+SpecialFolder]::LocalApplicationData)',('$LocalData='''+(Join-Path $o 'test-localdata')+''''))
$head=[regex]::Replace($head,'(?ms)^function RunningObs\s*\{.*?\r?\n\}','function RunningObs { }',1)
$head=$head.Substring(0,$head.IndexOf('try{[void]$form.ShowDialog()}'))
$tail=[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'ui-test-tail-1.0.9.ps1'),[Text.Encoding]::UTF8)
$env:HUD_SETUP_SELF=Join-Path $r 'installer/src/payload.dat'
& ([ScriptBlock]::Create($head+[Environment]::NewLine+$tail))