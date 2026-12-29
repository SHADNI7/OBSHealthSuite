# OBS Health Suite — narrow Windows PowerShell 5.1 file transaction core.
# No OBS launch/stop, collection/profile edits, recursive deletion, network or elevation.
# GUI supplies ValidateObs(exe), ProgramData, LocalData. Index 0 = standard, 1 = portable.
# Only released packages with independently verified bytes are accepted.
$NewSHA='__DLL_SHA256__'
$NewLength=__DLL_LENGTH__
$PreviousSuiteSHA='e0feab79fa49a50b5daa93b27aec3366990b239435354c406c3f655653f37ff4'
$PreviousSuiteLength=1503744
$PreviousSuite101SHA='472f16f878ea4067d9cde3c27be754a668e1972aa8f99863b3bc4271ceff74d0'
$PreviousSuite101Length=1504256
$PreviousSuite102SHA='92cc59ffa0d3348fb073ce898ef8ea96520d00e04359a6cb12912d7b89febc25'
$PreviousSuite102Length=1511936
$PreviousSuite103SHA='567db5e8aa4a5b34b6952a4f1c166b1cefd053e43080796610b1109ba09bd372'
$PreviousSuite103Length=1527296
$PreviousSuite104SHA='65d80646b9463989e47bf64bc6c19400548893e4fce48aed0322f366b30c5b40'
$PreviousSuite104Length=1534464
$PreviousSuite105SHA='e18ac9160709f71e5514f93f4d0fa3e98548b6a1d38c5d05f6b458250492620c'
$PreviousSuite105Length=1545216
$PreviousLocalSuite106SHA='1e21421726034593b35683d601c277b258bd329a05572b5ef8859c5bff367f51'
$PreviousLocalSuite106Length=1550336
$HudLeaf='obs-health-suite.dll'
$HudUtf8=[Text.UTF8Encoding]::new($false)

function RunningObs {
    @(Get-Process -ErrorAction Stop | Where-Object {$_.ProcessName -in @('obs64','obs32','obs')})
}
function CheckClosed {
    if(@(RunningObs).Count -gt 0){throw 'OBS открыт. Завершите эфир/запись, полностью закройте OBS и повторите.'}
}
function HudFullPath([string]$path){
    if([string]::IsNullOrWhiteSpace($path) -or $path -notmatch '^[A-Za-z]:\\'){throw 'Разрешён только локальный абсолютный путь Windows.'}
    $full=[IO.Path]::GetFullPath($path)
    if($full -notmatch '^[A-Za-z]:\\' -or $full.Substring(3) -match '[:<>|?*"]'){throw ('Недопустимый путь: '+$path)}
    return $full
}
function HudItem([string]$path){
    try{return Get-Item -LiteralPath $path -Force -ErrorAction Stop}
    catch [System.Management.Automation.ItemNotFoundException]{return $null}
    # All other errors, including access denied, fail closed.
}
function HudCheckItem($item,[bool]$directory,[string]$path){
    if($null -eq $item){return}
    if(($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0){throw ('Ссылка/junction в пути запрещена: '+$path)}
    if([bool]$item.PSIsContainer -ne $directory){throw ('Конфликт файла и папки: '+$path)}
}
function HudAssertPath([string]$path,[bool]$directory){
    $full=HudFullPath $path
    $chain=New-Object 'System.Collections.Generic.List[string]'
    $cur=$full
    while($cur){
        $chain.Insert(0,$cur)
        $parent=[IO.Path]::GetDirectoryName($cur)
        if(-not $parent -or $parent -eq $cur){break}
        $cur=$parent
    }
    # Root-to-leaf, never inspect a child through a known reparse ancestor.
    for($i=0;$i -lt $chain.Count;$i++){
        $item=HudItem $chain[$i]
        $isDir=($i -lt ($chain.Count - 1)) -or $directory
        HudCheckItem $item $isDir $chain[$i]
        if($null -eq $item){
            if($i -eq 0){throw ('Диск недоступен: '+$chain[$i])}
            return $full
        }
    }
    return $full
}
function HudHash([byte[]]$bytes){
    $sha=[Security.Cryptography.SHA256]::Create()
    try{return ([BitConverter]::ToString($sha.ComputeHash($bytes))).Replace('-','').ToLowerInvariant()}finally{$sha.Dispose()}
}
function HudHashBytes([byte[]]$bytes){return (HudHash $bytes)}
function HudEqual([byte[]]$a,[byte[]]$b){
    return ($null -ne $a -and $null -ne $b -and $a.Length -eq $b.Length -and [System.Collections.StructuralComparisons]::StructuralEqualityComparer.Equals($a,$b))
}
function HudRead([string]$path){
    $null=HudAssertPath $path $false
    $f=[IO.File]::Open($path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try{
        # Bound local input; the three recognized Doctor releases are under 1 MiB.
        if($f.Length -le 0 -or $f.Length -gt 8388608){throw ('Неожиданный размер DLL: '+$path)}
        [byte[]]$bytes=New-Object byte[] ([int]$f.Length)
        $offset=0
        while($offset -lt $bytes.Length){
            $n=$f.Read($bytes,$offset,$bytes.Length-$offset)
            if($n -le 0){throw ('Неполное чтение файла: '+$path)}
            $offset+=$n
        }
        if($f.ReadByte() -ne -1){throw ('Файл изменился при чтении: '+$path)}
        return ,$bytes
    }finally{$f.Dispose()}
}
function HudKnown([byte[]]$bytes){
    $sha=HudHash $bytes
    if(($bytes.Length -eq $NewLength -and $sha -eq $NewSHA) -or ($bytes.Length -eq $PreviousLocalSuite106Length -and $sha -eq $PreviousLocalSuite106SHA) -or ($bytes.Length -eq $PreviousSuiteLength -and $sha -eq $PreviousSuiteSHA) -or ($bytes.Length -eq $PreviousSuite101Length -and $sha -eq $PreviousSuite101SHA) -or ($bytes.Length -eq $PreviousSuite102Length -and $sha -eq $PreviousSuite102SHA) -or ($bytes.Length -eq $PreviousSuite103Length -and $sha -eq $PreviousSuite103SHA) -or ($bytes.Length -eq $PreviousSuite104Length -and $sha -eq $PreviousSuite104SHA) -or ($bytes.Length -eq $PreviousSuite105Length -and $sha -eq $PreviousSuite105SHA)){return $sha}
    throw ('Неизвестная версия DLL (SHA-256 '+$sha+'). Операция отменена.')
}
function HudWriteNew([string]$path,[byte[]]$bytes){
    $null=HudAssertPath $path $false
    $f=[IO.File]::Open($path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try{$f.Write($bytes,0,$bytes.Length);$f.Flush($true)}finally{$f.Dispose()}
}
function HudEnsureDirectory([string]$path){
    $null=HudAssertPath $path $true
    [IO.Directory]::CreateDirectory($path)|Out-Null
    $null=HudAssertPath $path $true
}
function HudExists([string]$path){
    $null=HudAssertPath $path $false
    $item=HudItem $path;HudCheckItem $item $false $path
    return ($null -ne $item)
}
function HudExact([string]$path,[byte[]]$bytes){
    if(-not (HudExists $path)){return $false}
    return (HudEqual (HudRead $path) $bytes)
}
function HudSibling([string]$path,[string]$suffix){
    $parent=[IO.Path]::GetDirectoryName($path)
    return (Join-Path $parent ('.obs-health-suite-'+[guid]::NewGuid().ToString('N')+'.'+$suffix))
}
function HudCandidate([string]$path,[string]$kind){
    $full=HudAssertPath $path $false
    return [pscustomobject]@{Path=$full;Kind=$kind;Exists=$false;SHA=$null;OldLength=0}
}
function HudCheckFreshNamespace([string]$modernPath,[string]$ownStage=$null){
    # Fresh installation may reuse only empty folders from a previous removal.
    # Inspect the exact namespace, never another plugin and never recurse.
    $root=[IO.Path]::GetDirectoryName($modernPath)
    $null=HudAssertPath $root $true
    if($null -eq (HudItem $root)){return}
    foreach($child in @(Get-ChildItem -LiteralPath $root -Force -ErrorAction Stop)){
        if($ownStage -and $child.FullName -ieq $ownStage){HudCheckItem $child $false $child.FullName;continue}
        if($child.Name -ine 'bin' -and $child.Name -ine 'data'){throw ('Папка нового плагина содержит неизвестный файл/папку: '+$child.FullName)}
        HudCheckItem $child $true $child.FullName
        if($child.Name -ieq 'data'){
            if(@(Get-ChildItem -LiteralPath $child.FullName -Force -ErrorAction Stop).Count){throw ('Папка data не пуста: '+$child.FullName)}
        }else{
            foreach($arch in @(Get-ChildItem -LiteralPath $child.FullName -Force -ErrorAction Stop)){
                if($arch.Name -ine '64bit'){throw ('Неизвестный путь: '+$arch.FullName)}
                HudCheckItem $arch $true $arch.FullName
                if(@(Get-ChildItem -LiteralPath $arch.FullName -Force -ErrorAction Stop).Count){throw ('Папка прежнего плагина не пуста: '+$arch.FullName)}
            }
        }
    }
}
# Official OBS 33 Windows layout:
# https://obsproject.com/kb/legacy-plugin-developer-info
# Portable mode ignores ProgramData. Per-user paths and old ProgramData
# bin/64bit form are collision checks only, never installation/removal targets.
function DoctorUnsupportedLocations([string]$root,[int]$index,[string]$modernBase){
    $paths=New-Object 'System.Collections.Generic.List[string]'
    $paths.Add((Join-Path $modernBase 'bin\64bit\obs-health-suite.dll'))
    if($index -eq 0){
        $roaming=[Environment]::GetFolderPath([Environment+SpecialFolder]::ApplicationData)
        foreach($u in @($roaming,$LocalData)){
            if(-not $u){continue}
            $pluginBase=Join-Path (HudAssertPath $u $true) 'obs-studio\plugins'
            $paths.Add((Join-Path $pluginBase 'obs-health-suite\obs-health-suite.dll'))
            $paths.Add((Join-Path $pluginBase 'obs-health-suite\bin\64bit\obs-health-suite.dll'))
            $paths.Add((Join-Path $pluginBase 'obs-health-suite.dll'))
            $paths.Add((Join-Path $u 'obs-studio\obs-plugins\64bit\obs-health-suite.dll'))
        }
    }else{
        $portableConfig=Join-Path $root 'config\obs-studio\plugins'
        $paths.Add((Join-Path $portableConfig 'obs-health-suite\obs-health-suite.dll'))
        $paths.Add((Join-Path $portableConfig 'obs-health-suite\bin\64bit\obs-health-suite.dll'))
    }
    foreach($p in $paths){
        if(HudExists $p){throw ('Найдена DLL в неподдерживаемом для этого установщика расположении: '+$p+'. Установка/удаление отменены во избежание дубликатов; перенесите плагин вручную после резервного копирования.')}
    }
}
# Explicit, hash-verified removal of the two historical standalone modules.
# Never enumerate recursively, remove other DLLs, folders, configs or profiles.
$SuiteLegacyKnown=@{
 'stream-health-hud'=@('154002de14416a6c36e013b4b750f25f81c75f132fafde661be7287e824a9a7c')
 'obs-stability-doctor'=@(
  '01032d2573348056e7b23e05257389e38bcb05aa1095e3f6b836d47b5c1805b6',
  '89b3d71e8040d57fb8d4ebdc9cb98b9060cef56f0f91af85dc433a1edecda204',
  '3a4372fcec857d5d73ba8778bd1562a2eced886536e530199d385bf1959407bc',
  'dbf1b8d68e489e2e36f64651ad93c81206a23945f15d87edf304c5c407168687',
  '56fee401443d2d26a404aac2ffcea85075205e0dfee3f2bc58bb4ed646176f3f',
  'abd4132d0c1826fa65bea8eec856369d6cd25eec2094db9241e1b6a92e36aa0e',
  'dafe1fecb389be74cbd286c79983dd3b8af5e78b150f5f2d79ce0388f0b5dcc1',
  '2e8f120116a04979664571a10d8ce1712a07b4389cc9b7fa09bf6f65588995f2',
  'c6aff7e66751fa56bda70602b20670d064f7c5d5e6df9f425330195d56696bf0',
  'b8bd788ac4427365a11ab61e49980460b647438af79d099bd33bc74a1ae40b5d',
  '859e7a0b578d9848648a85fa35a3bf4945d1a35ccc6b64dc7b04c53c6539ff3b',
  '46c2eab42740361abdec188c4bb21a3590811be35a114b711093e15f1026ff5e',
  '281709335081672585a4b9e8d67a7c91b5ba46f9e38785122a44dead12643cf4',
  '473cbb295ab8a78edd9818d7b980237d7ead3607fe75abc871b4be4155cd3e0b',
  '98c3b5f7b995c6c633548e3a91d8c7c64424582b36386054975df087f438403b',
  '055a6e591c2fd6c222d4e7c19d339ea38e3ae45e508d95b5025ae8b44282e39',
  '1c01bcc94afdced77734ffef266dcfbc97054675f7392817ca4416fcdddf2089',
  '5c16b9ea7e6052c6043df5605b1f1be6289d23a8437f367a4b8f56b676727b71'
 )
}
function SuiteOriginalPaths([string]$root,[int]$index){
    $root=HudAssertPath $root $true
    if($index -notin @(0,1)){throw 'Не выбран режим OBS.'}
    $roots=New-Object 'System.Collections.Generic.List[string]'
    $roots.Add((Join-Path $root 'plugins'))
    if($index -eq 0){
        if($ProgramData){$roots.Add((Join-Path (HudAssertPath $ProgramData $true) 'obs-studio\plugins'))}
        foreach($u in @([Environment]::GetFolderPath([Environment+SpecialFolder]::ApplicationData),$LocalData)){
            if($u){$roots.Add((Join-Path (HudAssertPath $u $true) 'obs-studio\plugins'))}
        }
    }else{
        $roots.Add((Join-Path $root 'config\obs-studio\plugins'))
    }
    $unique=New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    foreach($name in @('stream-health-hud','obs-stability-doctor')){
        $leaf=$name+'.dll'
        $paths=@((Join-Path $root ('obs-plugins\64bit\'+$leaf)))
        foreach($place in $roots){
            $paths+=@((Join-Path $place ($name+'\'+$leaf)),(Join-Path $place ($name+'\bin\64bit\'+$leaf)),(Join-Path $place $leaf))
        }
        foreach($path in $paths){
            $full=HudAssertPath $path $false
            if($unique.Add($full)){[pscustomobject]@{Name=$name;Path=$full}}
        }
    }
}
function SuiteFindOriginalPlugins([string]$root,[int]$index){
    foreach($candidate in @(SuiteOriginalPaths $root $index)){
        if(HudExists $candidate.Path){
            [byte[]]$bytes=HudRead $candidate.Path
            $hash=HudHash $bytes
            [pscustomobject]@{Name=$candidate.Name;Path=$candidate.Path;SHA=$hash;Length=$bytes.Length;Known=($hash -in $SuiteLegacyKnown[$candidate.Name])}
        }
    }
}
function SuiteCheckOriginalPlugins([string]$root,[int]$index){
    $conflicts=@(SuiteFindOriginalPlugins $root $index)
    if($conflicts.Count){throw ('Найдены отдельные плагины: '+(($conflicts|ForEach-Object {$_.Path}) -join '; ')+'. Сначала используйте кнопку «Удалить старые плагины».')}
}
function SuiteSameOriginals($expected,$actual){
    $a=@($expected|Sort-Object Path);$b=@($actual|Sort-Object Path)
    if($a.Count -ne $b.Count){return $false}
    for($i=0;$i -lt $a.Count;$i++){
        if($a[$i].Path -ine $b[$i].Path -or $a[$i].SHA -ne $b[$i].SHA -or $a[$i].Length -ne $b[$i].Length -or $a[$i].Known -ne $b[$i].Known){return $false}
    }
    return $true
}
function SuiteMoveLegacy([string]$source,[string]$destination){[IO.File]::Move($source,$destination)}
function SuiteApplyOldRemoval($v,[int]$index,$expected){
    CheckClosed
    $fresh=ValidateObs $v.Exe
    if($fresh.Root -ine $v.Root -or $fresh.Exe -ine $v.Exe -or $fresh.PortableMarker -ne $v.PortableMarker){throw 'Выбранный OBS изменился.'}
    $null=ResolveTarget $fresh $index
    $actual=@(SuiteFindOriginalPlugins $fresh.Root $index)
    if(-not (SuiteSameOriginals $expected $actual)){throw 'Список старых модулей изменился. Ничего не удалено; проверьте список заново.'}
    if(!$actual.Count){throw 'Старые отдельные модули не найдены.'}
    if(@($actual|Where-Object {!$_.Known}).Count){throw 'Обнаружены неизвестные версии DLL. Установщик не удаляет их автоматически.'}
    if(-not $LocalData){throw 'Не доступна папка резервных копий.'}
    $dir=Join-Path (HudAssertPath $LocalData $true) ('OBSHealthSuite\InstallerBackups\legacy-'+[DateTime]::Now.ToString('yyyyMMdd-HHmmss')+'-'+[guid]::NewGuid().ToString('N'))
    $entries=New-Object 'System.Collections.Generic.List[object]'
    $moved=New-Object 'System.Collections.Generic.List[object]'
    HudEnsureDirectory $dir
    try{
       $n=0
       foreach($item in $actual){
          $n++
          [byte[]]$bytes=HudRead $item.Path
          if($bytes.Length -ne $item.Length -or (HudHash $bytes) -ne $item.SHA){throw 'Модуль изменился до сохранения копии.'}
          $relative=('{0:D2}-{1}\{1}.dll' -f $n,$item.Name)
          $backup=Join-Path $dir $relative
          HudEnsureDirectory ([IO.Path]::GetDirectoryName($backup))
          HudWriteNew $backup $bytes
          if(-not (HudExact $backup $bytes)){throw 'Резервная копия не прошла проверку.'}
          $saved=HudSibling $item.Path 'removed.saved'
          $entries.Add([pscustomobject]@{Item=$item;Bytes=$bytes;Backup=$backup;Relative=$relative;Saved=$saved})
       }
       $manifest=@{Version=1;Action='remove-standalone-modules';Files=@($entries|ForEach-Object {@{Path=$_.Item.Path;SHA256=$_.Item.SHA;Length=$_.Item.Length;Backup=$_.Relative}})}
       HudWriteNew (Join-Path $dir 'restore-info.json') ($HudUtf8.GetBytes(($manifest|ConvertTo-Json -Depth 5)))
       $guide="Восстановление вручную: закройте OBS, проверьте SHA-256 резервной DLL из restore-info.json, скопируйте только выбранный файл обратно в указанный Path, если путь свободен. Не восстанавливайте старые DLL одновременно с OBS Health Suite: конфликт ID. Настройки и сцены не затронуты."
       HudWriteNew (Join-Path $dir 'README-restore.txt') ($HudUtf8.GetBytes($guide))
       CheckClosed
       if(-not (SuiteSameOriginals $actual @(SuiteFindOriginalPlugins $fresh.Root $index))){throw 'Список модулей изменился перед удалением.'}
       foreach($entry in $entries){
          CheckClosed
          if(-not (HudExact $entry.Item.Path $entry.Bytes) -or -not (HudExact $entry.Backup $entry.Bytes)){throw 'Модуль или копия изменились: '+$entry.Item.Path}
          # Track attempted moves, even if a test or filesystem throws after moving.
          $moved.Add($entry)
          SuiteMoveLegacy $entry.Item.Path $entry.Saved
          if(-not (HudExact $entry.Saved $entry.Bytes) -or (HudExists $entry.Item.Path)){throw 'Перемещение не проверено: '+$entry.Item.Path}
       }
       if(@(SuiteFindOriginalPlugins $fresh.Root $index).Count){throw 'После перемещения обнаружен старый модуль. Отмена.'}
       foreach($entry in $entries){if(-not (HudExact $entry.Backup $entry.Bytes)){throw 'Резервная копия больше не доступна.'}}
    }catch{
       $why=$_.Exception.Message;$recovery=@()
       for($i=$moved.Count-1;$i -ge 0;$i--){
          $entry=$moved[$i]
          try{if(HudExists $entry.Saved){HudRestoreMoved $entry.Item.Path $entry.Saved;$recovery+=('Восстановлен: '+$entry.Item.Path)}}
          catch{$recovery+=('Не удалось восстановить: '+$entry.Saved+' — '+$_.Exception.Message)}
       }
       throw ($why+[Environment]::NewLine+($recovery -join [Environment]::NewLine)+[Environment]::NewLine+'Резервная копия: '+$dir)
    }
    $left=@()
    foreach($entry in $entries){
       try{CheckClosed;if(-not (HudExact $entry.Backup $entry.Bytes) -or -not (HudDeleteExact $entry.Saved $entry.Bytes)){$left+=$entry.Saved}}catch{$left+=$entry.Saved}
    }
    return [pscustomobject]@{Message=('Удалены старые плагины: '+$entries.Count+'. Настройки и сцены сохранены.');Backup=$dir;Leftover=($left -join '; ');Count=$entries.Count}
}
function ResolveTarget($v,[int]$index,[bool]$checkFresh=$true,[string]$ownStage=$null){
    if($index -ne 0 -and $index -ne 1){throw 'Не выбран режим OBS.'}
    foreach($override in @('OBS_PLUGINS_PATH','OBS_PLUGINS_DATA_PATH','OBS_LEGACY_PLUGINS_PATH','OBS_LEGACY_PLUGINS_DATA_PATH')){
        foreach($scope in @([EnvironmentVariableTarget]::Process,[EnvironmentVariableTarget]::User,[EnvironmentVariableTarget]::Machine)){
            if(-not [string]::IsNullOrWhiteSpace([Environment]::GetEnvironmentVariable($override,$scope))){throw ('Обнаружен нестандартный путь плагинов OBS ('+$override+'). Установка в произвольную папку не выполняется; проверьте настройки вручную.')}
        }
    }
    if($null -eq $v -or $v.Version -notmatch '^33\.0\.3(?:\D|$)'){throw 'Требуется именно OBS Studio 33.0.3 x64.'}
    $root=HudAssertPath $v.Root $true
    $null=HudAssertPath $v.Exe $false
    $legacy=HudCandidate (Join-Path $root 'obs-plugins\64bit\obs-health-suite.dll') 'Legacy'
    if($index -eq 0){
        if($v.PortableMarker){throw 'В этой папке включён portable-режим. Выберите Portable OBS.'}
        if(-not $ProgramData){throw 'Папка ProgramData недоступна.'}
        $base=Join-Path (HudAssertPath $ProgramData $true) 'obs-studio\plugins\obs-health-suite'
        $modern=HudCandidate (Join-Path $base $HudLeaf) 'Modern'
    }else{
        # Portable installation is scoped exclusively to the selected OBS root.
        $base=Join-Path $root 'plugins\obs-health-suite'
        $modern=HudCandidate (Join-Path $base $HudLeaf) 'Portable'
    }
    DoctorUnsupportedLocations $root $index $base
    $candidates=@($modern,$legacy)
    $found=@()
    foreach($c in $candidates){
        if(HudExists $c.Path){$found+=,$c}
    }
    if($found.Count -gt 1){throw ('Найдено несколько DLL: '+(($found|ForEach-Object {$_.Path}) -join '; ')+'. Ничего не изменено; сначала устраните неоднозначность вручную.')}
    if($found.Count -eq 0){if($checkFresh){HudCheckFreshNamespace $modern.Path $ownStage};return $modern}
    $target=$found[0]
    [byte[]]$bytes=HudRead $target.Path
    try{$target.SHA=HudKnown $bytes}catch{throw ($_.Exception.Message+' Путь: '+$target.Path)}
    $target.Exists=$true;$target.OldLength=$bytes.Length
    return $target
}
function HudSameTarget($expected,$actual){
    return ($null -ne $expected -and $null -ne $actual -and $expected.Path -ieq $actual.Path -and
            $expected.Kind -eq $actual.Kind -and $expected.Exists -eq $actual.Exists -and
            $expected.SHA -eq $actual.SHA -and $expected.OldLength -eq $actual.OldLength)
}
function HudRevalidate($v,[int]$index,$expected,[string]$ownStage=$null){
    CheckClosed
    $fresh=ValidateObs $v.Exe
    if($fresh.Root -ine $v.Root -or $fresh.Exe -ine $v.Exe -or $fresh.Version -notmatch '^33\.0\.3(?:\D|$)' -or $fresh.PortableMarker -ne $v.PortableMarker){throw 'Выбранный OBS или его режим изменился. Операция отменена.'}
    $current=ResolveTarget $fresh $index $true $ownStage
    if(-not (HudSameTarget $expected $current)){throw 'Состояние DLL или путь изменились после выбора. Проверьте путь ещё раз.'}
    CheckClosed
    return $current
}
function HudBackup($target,[byte[]]$bytes,[string]$action){
    if(-not $LocalData){throw 'Папка LocalAppData недоступна: резервная копия обязательна.'}
    $dir=Join-Path (HudAssertPath $LocalData $true) ('OBSHealthSuite\InstallerBackups\'+[DateTime]::Now.ToString('yyyyMMdd-HHmmss')+'-'+[guid]::NewGuid().ToString('N'))
    $file=Join-Path $dir $HudLeaf
    try{
        HudEnsureDirectory $dir
        HudWriteNew $file $bytes
        if(-not (HudExact $file $bytes)){throw 'Побайтовая проверка резервной копии не пройдена.'}
        $receipt="Target="+$target.Path+"`r`nSHA256="+(HudHash $bytes)+"`r`nAction="+$action+"`r`n"
        HudWriteNew (Join-Path $dir 'restore-info.txt') ($HudUtf8.GetBytes($receipt))
    }catch{throw ($_.Exception.Message+' Папка резервной копии: '+$dir)}
    return [pscustomobject]@{Dir=$dir;File=$file}
}
function HudDeleteExact([string]$path,[byte[]]$bytes){
    # Only transaction-owned random sibling names ever reach this function.
    # No recursive directory deletion; never call on the live DLL pathname.
    if([IO.Path]::GetFileName($path) -notmatch '^\.obs-health-suite-[0-9a-f]{32}\.(?:new|original\.saved|removed\.saved|rollback\.saved|conflict\.saved)$'){throw 'Очистка запрещена: это не временное имя этой транзакции.'}
    if(HudExact $path $bytes){[IO.File]::Delete($path);return (-not (HudExists $path))}
    return $false
}
function HudRestoreMoved([string]$path,[string]$saved){
    # Restore byte-for-byte actual moved file, even if a concurrent edit made it
    # differ from the original snapshot. Never overwrite an occupied pathname.
    CheckClosed
    if(-not (HudExists $saved)){throw ('Перенесённый файл недоступен: '+$saved)}
    if(HudExists $path){throw ('Не перезаписываем возникший файл: '+$path)}
    [IO.File]::Move($saved,$path)
}
function HudRestoreReplace([string]$path,[string]$displaced,[byte[]]$newBytes){
    CheckClosed
    if(-not (HudExists $displaced)){throw ('Вытесненный оригинал недоступен: '+$displaced)}
    if(-not (HudExists $path)){HudRestoreMoved $path $displaced;return $null}
    if(-not (HudExact $path $newBytes)){throw ('Файл изменился одновременно; не перезаписываем: '+$path)}
    # Preserve the actual displaced file and use an atomic inverse Replace.
    [byte[]]$actual=HudRead $displaced
    $rejected=HudSibling $path 'rollback.saved'
    if(-not (HudExact $displaced $actual) -or -not (HudExact $path $newBytes)){throw 'Конкурентное изменение при откате.'}
    CheckClosed
    try{[IO.File]::Replace($displaced,$path,$rejected,$false)}catch{throw ($_.Exception.Message+' Проверьте копии: '+$displaced+'; '+$rejected)}
    if(-not (HudExact $path $actual)){throw ('Проверка отката не пройдена; сохранён файл: '+$rejected)}
    if(-not (HudExact $rejected $newBytes)){
        # A conflicting edit raced the inverse Replace. Preserve that file;
        # restore it only while our restored original still occupies target.
        $preserved=HudSibling $path 'conflict.saved'
        if(HudExact $path $actual){
            [IO.File]::Replace($rejected,$path,$preserved,$false)
            throw ('Конкурентный файл сохранён/возвращён; исходная копия: '+$preserved)
        }
        throw ('Конкурентный файл сохранён; восстановите вручную: '+$rejected)
    }
    if(-not (HudDeleteExact $rejected $newBytes)){return $rejected}
    return $null
}
function HudRollbackFresh([string]$path,[byte[]]$newBytes){
    CheckClosed
    if(-not (HudExists $path)){return $null}
    if(-not (HudExact $path $newBytes)){throw ('Не перезаписываем и не удаляем изменённый файл: '+$path)}
    $saved=HudSibling $path 'rollback.saved'
    [IO.File]::Move($path,$saved)
    if(-not (HudExact $saved $newBytes)){
        try{HudRestoreMoved $path $saved}catch{throw ($_.Exception.Message+' Сохранён файл: '+$saved)}
        throw 'Обнаружено конкурентное изменение; файл возвращён без перезаписи.'
    }
    if(-not (HudDeleteExact $saved $newBytes)){return $saved}
    return $null
}
function HudResult([string]$message,$backup,$leftover){
    return [pscustomobject]@{Message=$message;Backup=$(if($backup){$backup.Dir}else{$null});Leftover=$leftover}
}
function ApplyInstall($v,[int]$index,$expectedTarget,[byte[]]$newBytes){
    SuiteCheckOriginalPlugins (HudAssertPath $v.Root $true) $index
if($null -eq $newBytes -or $newBytes.Length -ne $NewLength -or (HudHash $newBytes) -ne $NewSHA){throw 'Контрольная сумма установочной DLL не совпадает. Операция отменена.'}
    $target=HudRevalidate $v $index $expectedTarget
    if($target.Exists -and $target.SHA -eq $NewSHA){return (HudResult 'Эта версия уже установлена. Ничего не изменено.' $null $null)}
    $path=$target.Path;$backup=$null;$stage=$null;$displaced=$null;$committed=$false;$replaceAttempted=$false;$moveAttempted=$false
    [byte[]]$oldBytes=$null
    try{
        if($target.Exists){
            $oldBytes=HudRead $path
            if((HudKnown $oldBytes) -ne $target.SHA){throw 'Исходная DLL изменилась. Операция отменена.'}
            $backup=HudBackup $target $oldBytes 'update'
        }else{HudEnsureDirectory ([IO.Path]::GetDirectoryName($path))}
        $stage=HudSibling $path 'new';$displaced=HudSibling $path 'original.saved'
        HudWriteNew $stage $newBytes
        if(-not (HudExact $stage $newBytes)){throw 'Проверка временной DLL не пройдена.'}
        $null=HudRevalidate $v $index $target $stage
        if(-not (HudExact $stage $newBytes)){throw 'Временная DLL изменилась. Операция отменена.'}
        if($target.Exists){
            if(-not (HudExact $path $oldBytes) -or -not (HudExact $backup.File $oldBytes)){throw 'Оригинал или резервная копия изменились. Операция отменена.'}
            CheckClosed
            $replaceAttempted=$true
            [IO.File]::Replace($stage,$path,$displaced,$false)
            $committed=$true
            if(-not (HudExact $displaced $oldBytes)){throw 'Вытесненный оригинал отличается от проверенного снимка. Обнаружено конкурентное изменение.'}
        }else{
            CheckClosed
            $moveAttempted=$true
            [IO.File]::Move($stage,$path);$committed=$true
        }
        if(-not (HudExact $path $newBytes)){throw 'Итоговая проверка установленной DLL не пройдена.'}
        $after=ResolveTarget $v $index
        if(-not $after.Exists -or $after.Path -ine $path -or $after.SHA -ne $NewSHA){throw 'После операции путь/версия DLL неоднозначны.'}
    }catch{
        $why=$_.Exception.Message;$recovery=''
        try{
            if($target.Exists -and $replaceAttempted -and $displaced -and (HudExists $displaced)){
                $left=HudRestoreReplace $path $displaced $newBytes
                if($left){$recovery+=' Сохранён файл отката: '+$left}
            }elseif(-not $target.Exists -and ($committed -or ($moveAttempted -and -not (HudExists $stage)))){
                $left=HudRollbackFresh $path $newBytes
                if($left){$recovery+=' Сохранён файл отката: '+$left}
            }elseif($target.Exists -and $replaceAttempted -and -not (HudExact $path $oldBytes)){
                $recovery+=' Автоматический откат не подтверждён; используйте резервную копию.'
            }
        }catch{$recovery+=' Откат не завершён: '+$_.Exception.Message}
        if($stage){try{if((HudExists $stage) -and -not (HudDeleteExact $stage $newBytes)){$recovery+=' Сохранён временный файл: '+$stage}}catch{$recovery+=' Сохранён временный файл: '+$stage}}
        if($backup){$recovery+=' Резервная копия: '+$backup.Dir}
        if($displaced){try{if(HudExists $displaced){$recovery+=' Вытесненный файл: '+$displaced}}catch{$recovery+=' Проверьте файл: '+$displaced}}
        throw ($why+$recovery)
    }
    # Only delete displaced files after the committed DLL and backup were
    # checked. If cleanup is denied, keep the known copy and report its path.
    $leftover=$null
    if($target.Exists){
        try{
            CheckClosed
            if(-not (HudExact $backup.File $oldBytes) -or -not (HudDeleteExact $displaced $oldBytes)){$leftover=$displaced}
        }catch{$leftover=$displaced}
    }
    return (HudResult 'OBS Health Suite установлен.' $backup $leftover)
}
function ApplyRemoval($v,[int]$index,$expectedTarget){
    $target=HudRevalidate $v $index $expectedTarget
    if(-not $target.Exists){return (HudResult 'Плагин не установлен. Ничего не изменено.' $null $null)}
    $path=$target.Path;$backup=$null;$saved=$null;$moved=$false;$moveAttempted=$false
    [byte[]]$bytes=HudRead $path
    if((HudKnown $bytes) -ne $target.SHA){throw 'DLL изменилась. Операция отменена.'}
    try{
        $backup=HudBackup $target $bytes 'remove'
        $saved=HudSibling $path 'removed.saved'
        $null=HudRevalidate $v $index $target
        if(-not (HudExact $path $bytes) -or -not (HudExact $backup.File $bytes)){throw 'DLL или резервная копия изменились. Удаление отменено.'}
        CheckClosed
        $moveAttempted=$true
        [IO.File]::Move($path,$saved);$moved=$true
        if(-not (HudExact $saved $bytes)){throw 'Перенесённая DLL отличается от проверенного снимка.'}
        if(-not (HudExact $backup.File $bytes)){throw 'Проверенная резервная копия стала недоступна.'}
        $after=ResolveTarget $v $index $false
        if($after.Exists){throw 'Обнаружен конкурирующий файл после переноса. Удаление остановлено.'}
    }catch{
        $why=$_.Exception.Message;$recovery=''
        if($moveAttempted){try{if($moved -or (HudExists $saved)){HudRestoreMoved $path $saved;$recovery+=' Исходное имя восстановлено.'}}catch{$recovery+=' Откат не завершён: '+$_.Exception.Message+' Сохранён файл: '+$saved}}
        if($backup){$recovery+=' Резервная копия: '+$backup.Dir}
        throw ($why+$recovery)
    }
    # Live DLL name is already removed. Delete only the exact moved copy,
    # after checking the required backup again. Never delete any directory.
    $leftover=$null
    try{
        CheckClosed
        if(-not (HudExact $backup.File $bytes) -or -not (HudDeleteExact $saved $bytes)){$leftover=$saved}
    }catch{$leftover=$saved}
    return (HudResult 'OBS Health Suite удалён. Резервная копия сохранена.' $backup $leftover)
}



