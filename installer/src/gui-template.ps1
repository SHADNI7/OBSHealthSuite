# OBS Health Suite Installer - Windows PowerShell 5.1 + built-in WinForms.
$ErrorActionPreference='Stop'
Set-StrictMode -Version 2
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.IO.Compression
[System.Windows.Forms.Application]::EnableVisualStyles()

$Utf8=[Text.UTF8Encoding]::new($false)
$ProgramData=[System.Environment]::GetFolderPath([System.Environment+SpecialFolder]::CommonApplicationData)
$LocalData=[System.Environment]::GetFolderPath([System.Environment+SpecialFolder]::LocalApplicationData)
$SourceSHA='__ZIP_SHA256__'
$SourceLength=__ZIP_LENGTH__
$state=[pscustomobject]@{ObsExe=$null;DiscoveryNote='';Complete=$false;Busy=$false;LastRunning=$false;Target=$null;ThemeIndex=0;Palette=$null;LegacySnapshot=@();RemoveKind='none';LastLegacyBackup='';LastLegacyTarget='';ExitRequested=$false}
#--CORE-INSERT--
function MachineType([string]$path){
    $f=[IO.File]::OpenRead($path);$r=[IO.BinaryReader]::new($f)
    try{
        if($f.Length -lt 100 -or $r.ReadUInt16() -ne 0x5A4D){return 0}
        $f.Position=0x3c;$pe=$r.ReadUInt32()
        if($pe -gt $f.Length-26){return 0}
        $f.Position=$pe;if($r.ReadUInt32() -ne 0x4550){return 0}
        return $r.ReadUInt16()
    }finally{$r.Dispose();$f.Dispose()}
}
function PortableMarker([string]$root){
    foreach($name in @('portable_mode','portable_mode.txt','obs_portable_mode','obs_portable_mode.txt')){
        if(Test-Path -LiteralPath (Join-Path $root $name) -PathType Leaf){return $true}
    }
    return $false
}
function ValidateObs([string]$exe){
    if([string]::IsNullOrWhiteSpace($exe) -or -not (Test-Path -LiteralPath $exe -PathType Leaf)){throw 'OBS не найден. Выберите obs64.exe.'}
    if([IO.Path]::GetFileName($exe) -ine 'obs64.exe'){throw 'Нужен именно obs64.exe (Windows x64).'}
    $null=HudAssertPath $exe $false
    if((MachineType $exe) -ne 0x8664){throw 'Выбранный OBS не x64. Эта DLL предназначена для x64.'}
    $exe=[IO.Path]::GetFullPath($exe)
    $arch=Split-Path -Parent $exe;$bin=Split-Path -Parent $arch;$root=Split-Path -Parent $bin
    if([IO.Path]::GetFileName($arch) -ine '64bit' -or [IO.Path]::GetFileName($bin) -ine 'bin' -or [string]::IsNullOrWhiteSpace($root)){throw 'Нужен штатный путь OBS: bin\64bit\obs64.exe.'}
    $vi=[Diagnostics.FileVersionInfo]::GetVersionInfo($exe)
    $version=[string]$vi.ProductVersion
    if($version -notmatch '^33(\.|$)'){$version=[string]$vi.FileVersion}
    if($version -notmatch '^33(\.|$)' -and $vi.FileMajorPart -ne 33){throw ('Требуется OBS Studio 33 x64. Найдена версия: '+$version)}
    if($version -notmatch '^33(\.|$)'){$version=('{0}.{1}.{2}' -f $vi.FileMajorPart,$vi.FileMinorPart,$vi.FileBuildPart)}
    if($version -notmatch '^33\.0\.3(?:\D|$)'){throw ('Эта DLL собрана строго для OBS 33.0.3 x64; найдена версия '+$version+'.')}
    return [pscustomobject]@{Exe=$exe;Root=$root;Version=$version;PortableMarker=(PortableMarker $root);Exact=$true}
}
function FindObs {
    $paths=New-Object 'System.Collections.Generic.List[string]'
    foreach($p in @(RunningObs)){try{if($p.Path){$paths.Add([string]$p.Path)}}catch{}}
    foreach($root in @($env:ProgramW6432,$env:ProgramFiles,${env:ProgramFiles(x86)})){
        if($root){
            $paths.Add((Join-Path $root 'obs-studio\bin\64bit\obs64.exe'))
            $paths.Add((Join-Path $root 'Steam\steamapps\common\OBS Studio\bin\64bit\obs64.exe'))
        }
    }
    foreach($key in @('HKLM:\SOFTWARE\OBS Studio','HKCU:\SOFTWARE\OBS Studio','HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\OBS Studio','HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\OBS Studio')){
        try{
            $info=Get-ItemProperty -LiteralPath $key -ErrorAction Stop
            foreach($n in @('InstallLocation','InstallPath','(default)')){
                $v=$info.PSObject.Properties[$n]
                if($v -and $v.Value -and (Test-Path -LiteralPath $v.Value -PathType Container)){$paths.Add((Join-Path $v.Value 'bin\64bit\obs64.exe'))}
            }
        }catch{}
    }
    $found=@($paths | Where-Object {Test-Path -LiteralPath $_ -PathType Leaf} | ForEach-Object {[IO.Path]::GetFullPath($_)} | Sort-Object -Unique)
    if($found.Count -eq 1){return $found[0]}
    if($found.Count -gt 1){$state.DiscoveryNote='Найдено несколько OBS. Выберите нужный obs64.exe через «Обзор…».'}
    return $null
}
function SelectObs {
    $dlg=New-Object System.Windows.Forms.OpenFileDialog
    $dlg.Title='Выберите obs64.exe в папке OBS Studio 33.0.3'
    $dlg.Filter='OBS Studio x64 (obs64.exe)|obs64.exe';$dlg.CheckFileExists=$true
    try{
        if($dlg.ShowDialog($form) -eq [System.Windows.Forms.DialogResult]::OK){
            $state.ObsExe=$dlg.FileName
            AutoMode
        }
    }finally{$dlg.Dispose()}
}
function AutoMode {
    try{
        $v=ValidateObs $state.ObsExe
        $portable=$v.PortableMarker -or (Test-Path -LiteralPath (Join-Path $v.Root 'config\obs-studio') -PathType Container)
        foreach($p in @(RunningObs)){
            try{
                if($p.Path -and $p.Path -ieq $v.Exe){
                    $cmd=(Get-CimInstance Win32_Process -Filter ('ProcessId = '+$p.Id) -ErrorAction Stop).CommandLine
                    if($cmd -match '(?i)(^|\s)(--portable|-p)(\s|$)'){$portable=$true}
                }
            }catch{}
        }
        if($portable){$mode.SelectedIndex=1}
        else{$mode.SelectedIndex=0}
    }catch{$mode.SelectedIndex=0}
}

function GetPayload {
    $lines=[IO.File]::ReadAllLines($env:HUD_SETUP_SELF,[Text.Encoding]::UTF8)
    $a=[Array]::IndexOf($lines,'#--HUD-PAYLOAD-BEGIN--');$b=[Array]::IndexOf($lines,'#--HUD-PAYLOAD-END--')
    if($a -lt 0 -or $b -le $a+1){throw 'Встроенный исходный архив отсутствует.'}
    [byte[]]$zbytes=[Convert]::FromBase64String([string]::Join('', $lines[($a+1)..($b-1)]))
    if($zbytes.Length -ne $SourceLength -or (HudHashBytes $zbytes) -ne $SourceSHA){throw 'Контрольная сумма пакета не совпадает. Операция отменена.'}
    $mem=[IO.MemoryStream]::new($zbytes);$zip=[IO.Compression.ZipArchive]::new($mem,[IO.Compression.ZipArchiveMode]::Read)
    try{
        $entries=@($zip.Entries|Where-Object {$_.FullName -ceq 'obs-health-suite/obs-health-suite.dll'})
        if($entries.Count -ne 1 -or $entries[0].Length -ne $NewLength){throw 'Структура вложенного архива не распознана.'}
        $stream=$entries[0].Open();$m=[IO.MemoryStream]::new()
        try{$stream.CopyTo($m);[byte[]]$bytes=$m.ToArray()}finally{$stream.Dispose();$m.Dispose()}
        if($bytes.Length -ne $NewLength -or (HudHashBytes $bytes) -ne $NewSHA){throw 'DLL не прошла проверку SHA-256.'}
        return ,$bytes
    }finally{$zip.Dispose();$mem.Dispose()}
}
function SetProgress([int]$value,[string]$message,[System.Drawing.Color]$color){
    $barFill.Width=[int](($barTrack.Width)*[math]::Max(0,[math]::Min(100,$value))/100)
    $percent.Text=("$value%");$actionStatus.Text=$message;$actionStatus.ForeColor=$color
    $form.Refresh()
}
function ConfirmTarget {
    CheckClosed
    $v=ValidateObs $state.ObsExe
    $t=ResolveTarget $v $mode.SelectedIndex
    if(-not $state.Target -or $t.Path -ine $state.Target.Path -or $t.Exists -ne $state.Target.Exists -or $t.SHA -ine $state.Target.SHA){
        throw 'Состояние установки изменилось. Нажмите повторно после проверки отображаемого пути.'
    }
    return [pscustomobject]@{V=$v;T=$t;Index=$mode.SelectedIndex}
}
function ConfirmRemoval([string]$message,[string]$title){
    return ([Windows.Forms.MessageBox]::Show($form,$message,$title,[Windows.Forms.MessageBoxButtons]::YesNo,[Windows.Forms.MessageBoxIcon]::Warning,[Windows.Forms.MessageBoxDefaultButton]::Button2) -eq [Windows.Forms.DialogResult]::Yes)
}
function NotifyUser([string]$message,[bool]$warning){
    $icon=if($warning){[Windows.Forms.MessageBoxIcon]::Warning}else{[Windows.Forms.MessageBoxIcon]::Information}
    [Windows.Forms.MessageBox]::Show($form,$message,'OBS Health Suite',[Windows.Forms.MessageBoxButtons]::OK,$icon)|Out-Null
}
function OfferElevation($paths){
    if($mode.SelectedIndex -ne 0){return $false}
    $id=[Security.Principal.WindowsIdentity]::GetCurrent()
    try{$principal=New-Object Security.Principal.WindowsPrincipal($id);if($principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){return $false}}finally{$id.Dispose()}
    $protected=$false
    foreach($path in @($paths)){
        foreach($base in @($env:ProgramFiles,([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')),$ProgramData)){
            if($base -and $path.StartsWith($base.TrimEnd('\')+'\',[StringComparison]::OrdinalIgnoreCase)){$protected=$true}
        }
    }
    if(-not $protected){return $false}
    $exe=$env:SUITE_SETUP_EXECUTABLE
    if(-not $exe -or -not (Test-Path -LiteralPath $exe -PathType Leaf)){NotifyUser 'Путь защищён Windows. Запустите установщик от имени администратора, затем снова нажмите нужную кнопку.' $true;return $true}
    if(ConfirmRemoval 'Windows требует право администратора на этот путь. Перезапустить этот установщик с запросом UAC? Список файлов будет проверен и показан повторно, до удаления.' 'Права администратора'){
        try{Start-Process -FilePath $exe -Verb RunAs -ErrorAction Stop;$state.ExitRequested=$true}catch{NotifyUser ('Повышение прав отменено: '+$_.Exception.Message) $true}
    }
    return $true
}
function Operation([bool]$uninstall){
    $nl=[Environment]::NewLine
    try{
        SetProgress 5 'Проверка OBS и целостности путей…' $state.Palette.Text
        $c=ConfirmTarget
        if($uninstall -and $state.RemoveKind -eq 'legacy'){
            $snapshot=@($state.LegacySnapshot)
            if(!$snapshot.Count -or @($snapshot|Where-Object {!$_.Known}).Count){throw 'Нет полностью проверенного списка старых модулей.'}
            if(OfferElevation @($snapshot|ForEach-Object {$_.Path})){SetProgress 0 'Ожидается подтверждение прав.' $state.Palette.Warn;return}
            $lines=@($snapshot|ForEach-Object {$_.Path+'  [SHA-256 '+$_.SHA.Substring(0,12)+'…]'})
            $message='Удалить только следующие проверенные отдельные DLL?'+$nl+$nl+($lines -join $nl)+$nl+$nl+'Сначала будут созданы резервные копии и список путей восстановления. OBS Health Suite, профили, сцены, настройки, папки и другие файлы не удаляются.'
            if(-not (ConfirmRemoval $message 'Подтверждение удаления старых плагинов')){SetProgress 0 'Удаление отменено.' $state.Palette.Warn;return}
            SetProgress 30 'Создание копий и проверка старых DLL…' $state.Palette.Text
            $r=SuiteApplyOldRemoval $c.V $c.Index $snapshot
            SetProgress 100 $r.Message $state.Palette.Accent
            $state.LastLegacyBackup=$r.Backup;$state.LastLegacyTarget=$c.V.Root
            $details.Text='Резервная копия и инструкция: '+$r.Backup
            if($r.Leftover){$details.Text+=$nl+'Сохранён временный файл: '+$r.Leftover}
            NotifyUser ($r.Message+$nl+$details.Text) $false
            $state.LegacySnapshot=@();$state.RemoveKind='none';return
        }
        if($uninstall){
            if(-not $c.T.Exists){throw 'Нет установленной DLL OBS Health Suite.'}
            if(OfferElevation @($c.T.Path)){SetProgress 0 'Ожидается подтверждение прав.' $state.Palette.Warn;return}
            $q='Удалить только obs-health-suite.dll из:'+$nl+$c.T.Path+$nl+$nl+'Будет создана проверенная резервная копия. Настройки и сцены сохранятся.'
            if(-not (ConfirmRemoval $q 'Подтвердить удаление Suite')){SetProgress 0 'Удаление отменено.' $state.Palette.Warn;return}
            SetProgress 30 'Проверка старой DLL и резервная копия…' $state.Palette.Text
            $r=ApplyRemoval $c.V $c.Index $c.T
        }else{
            if(OfferElevation @($c.T.Path)){SetProgress 0 'Ожидается подтверждение прав.' $state.Palette.Warn;return}
            [byte[]]$bytes=GetPayload
            SetProgress 30 'Проверка архива и DLL по SHA-256.' $state.Palette.Text
            $r=ApplyInstall $c.V $c.Index $c.T $bytes
        }
        SetProgress 100 $r.Message $state.Palette.Accent
        $details.Text=if($r.Backup){'Резервная копия: '+$r.Backup}else{'Другие файлы и настройки OBS не изменены.'}
        if($r.Leftover){$details.Text+=$nl+'Сохранён временный файл: '+$r.Leftover}
        NotifyUser ($r.Message+$nl+$details.Text) $false
        $state.Complete=$true;$primary.Text='Закрыть';$primary.Enabled=$true
    }catch{SetProgress 0 'Операция остановлена. Проверьте сообщение.' $state.Palette.Warn;$details.Text=$_.Exception.Message;NotifyUser $details.Text $true}
}
# -------- WinForms UI / visual theme system --------
Add-Type -ReferencedAssemblies System.Windows.Forms,System.Drawing -TypeDefinition @"
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace SuiteSkin {
 public static class Native {
  [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr hwnd,int attr,ref int value,int sz);
  [DllImport("dwmapi.dll")] static extern int DwmGetWindowAttribute(IntPtr hwnd,int attr,out int value,int sz);
  [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr value);
  [DllImport("user32.dll")] static extern bool ReleaseCapture();
  [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr hwnd,int message,IntPtr wparam,IntPtr lparam);
  public static void ScrollDetails(IntPtr hwnd,int down){SendMessage(hwnd,0x115,new IntPtr(down==0?0:1),IntPtr.Zero);}
  public static void StartDrag(IntPtr hwnd){ReleaseCapture();SendMessage(hwnd,0xA1,new IntPtr(2),IntPtr.Zero);}
  public static void DpiAware(){ try{SetProcessDpiAwarenessContext(new IntPtr(-4));}catch{} }
  public static int ColorRef(Color c){return c.R|(c.G<<8)|(c.B<<16);}
  public static int[] Caption(IntPtr hwnd,Color bg,Color fg,Color border){
   int dark=1, corner=2, caption=ColorRef(bg), text=ColorRef(fg), edge=ColorRef(border);
   int[] result={-1,-1,-1};
   try{
    DwmSetWindowAttribute(hwnd,20,ref dark,4);
    DwmSetWindowAttribute(hwnd,33,ref corner,4);
    result[0]=DwmSetWindowAttribute(hwnd,35,ref caption,4);
    result[1]=DwmSetWindowAttribute(hwnd,36,ref text,4);
    result[2]=DwmSetWindowAttribute(hwnd,34,ref edge,4);
   }catch{}
   return result;
  }
  public static int CaptionColor(IntPtr hwnd){try{int n;return DwmGetWindowAttribute(hwnd,35,out n,4)==0?n:-1;}catch{return -1;}}
  public static int CaptionText(IntPtr hwnd){try{int n;return DwmGetWindowAttribute(hwnd,36,out n,4)==0?n:-1;}catch{return -1;}}
 }
 public static class Draw {
  public static GraphicsPath Round(RectangleF r,float radius) {
   var path=new GraphicsPath();
   float d=Math.Max(0,Math.Min(radius*2,Math.Min(r.Width,r.Height)));
   if(d<1){path.AddRectangle(r);return path;}
   path.AddArc(r.X,r.Y,d,d,180,90);path.AddArc(r.Right-d,r.Y,d,d,270,90);
   path.AddArc(r.Right-d,r.Bottom-d,d,d,0,90);path.AddArc(r.X,r.Bottom-d,d,d,90,90);
   path.CloseFigure();return path;
  }
 }
 public class SetupForm:Form{
  public bool PreventActivation;
  protected override bool ShowWithoutActivation {get{return PreventActivation;}}
 }
 public class Card:Panel{
  public int Curve=16;
  public Color Edge=Color.Transparent;
  public Card(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);DoubleBuffered=true;}
  protected override void OnPaintBackground(PaintEventArgs e){
   e.Graphics.Clear(Parent==null?BackColor:Parent.BackColor);e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
   float dpi=e.Graphics.DpiX/96f;
   using(var p=Draw.Round(new RectangleF(.6f,.6f,Math.Max(1,Width-1.2f),Math.Max(1,Height-1.2f)),Curve*dpi)){
    using(var b=new SolidBrush(BackColor))e.Graphics.FillPath(b,p);
    if(Edge.A!=0)using(var pen=new Pen(Edge,Math.Max(1,dpi)))e.Graphics.DrawPath(pen,p);
   }
  }
  protected override void OnResize(EventArgs e){base.OnResize(e);Invalidate();}
 }
 public class ActionButton:Button{
  bool hover,down;
  public Color Fill,HoverFill,DownFill,DisabledFill,Ink,DisabledInk,Border,FocusInk;
  public int Curve=13;
  public bool CloseGlyph=false;
  public ActionButton(){
   SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);
   DoubleBuffered=true;FlatStyle=FlatStyle.Flat;FlatAppearance.BorderSize=0;UseVisualStyleBackColor=false;
   AccessibleRole=AccessibleRole.PushButton;
  }
  public void Palette(Color fill,Color hoverFill,Color downFill,Color disabledFill,Color ink,Color disabledInk,Color border,Color focusInk) {
   Fill=fill;HoverFill=hoverFill;DownFill=downFill;DisabledFill=disabledFill;Ink=ink;DisabledInk=disabledInk;Border=border;FocusInk=focusInk;
   BackColor=fill;ForeColor=ink;Invalidate();
  }
  protected override void OnPaint(PaintEventArgs e){
   var g=e.Graphics;g.Clear(Parent==null?BackColor:Parent.BackColor);g.SmoothingMode=SmoothingMode.AntiAlias;
   float dpi=g.DpiX/96f;
   Color fill=!Enabled?DisabledFill:down?DownFill:hover?HoverFill:Fill;
   using(var path=Draw.Round(new RectangleF(1,1,Math.Max(1,Width-2),Math.Max(1,Height-2)),Curve*dpi)){
    using(var b=new SolidBrush(fill))g.FillPath(b,path);
    if(Border.A!=0)using(var p=new Pen(Border,Math.Max(1,dpi)))g.DrawPath(p,path);
   }
   if(Focused&&Enabled){using(var path=Draw.Round(new RectangleF(4,4,Math.Max(1,Width-8),Math.Max(1,Height-8)),Math.Max(2,Curve*dpi-4)))using(var p=new Pen(FocusInk,Math.Max(1,1.4f*dpi)))g.DrawPath(p,path);}
   if(CloseGlyph){
    // Draw the mark from the actual client midpoint, not font metrics.
    float cx=(Width-1)*.5f,cy=(Height-1)*.5f;
    float arm=Math.Min(5.2f*dpi,Math.Min(Width,Height)*.22f);
    using(var pen=new Pen(Enabled?Ink:DisabledInk,Math.Max(1.5f,1.7f*dpi))){
     pen.StartCap=LineCap.Round;pen.EndCap=LineCap.Round;
     g.DrawLine(pen,cx-arm,cy-arm,cx+arm,cy+arm);
     g.DrawLine(pen,cx-arm,cy+arm,cx+arm,cy-arm);
    }
    return;
   }
   if(Text=="▲"||Text=="▼"){
    float cx=(Width-1)*.5f,cy=(Height-1)*.5f,arm=Math.Min(4.0f*dpi,Height*.25f),sign=Text=="▲"?-1f:1f;
    using(var brush=new SolidBrush(Enabled?Ink:DisabledInk))g.FillPolygon(brush,new[]{new PointF(cx,cy+sign*arm),new PointF(cx-arm,cy-sign*arm*.72f),new PointF(cx+arm,cy-sign*arm*.72f)});
    return;
   }
   var r=new Rectangle(8,1,Math.Max(1,Width-16),Math.Max(1,Height-2));
   TextRenderer.DrawText(g,Text,Font,r,Enabled?Ink:DisabledInk,TextFormatFlags.VerticalCenter|TextFormatFlags.HorizontalCenter|TextFormatFlags.SingleLine|TextFormatFlags.EndEllipsis|TextFormatFlags.NoPrefix);
  }
  protected override void OnMouseEnter(EventArgs e){hover=true;Invalidate();base.OnMouseEnter(e);}
  protected override void OnMouseLeave(EventArgs e){hover=false;down=false;Invalidate();base.OnMouseLeave(e);}
  protected override void OnMouseDown(MouseEventArgs e){down=true;Invalidate();base.OnMouseDown(e);}
  protected override void OnMouseUp(MouseEventArgs e){down=false;Invalidate();base.OnMouseUp(e);}
  protected override void OnGotFocus(EventArgs e){base.OnGotFocus(e);Invalidate();}
  protected override void OnLostFocus(EventArgs e){down=false;base.OnLostFocus(e);Invalidate();}
  protected override void OnEnabledChanged(EventArgs e){base.OnEnabledChanged(e);Invalidate();}
  protected override void OnTextChanged(EventArgs e){base.OnTextChanged(e);Invalidate();}
 }
 public class ModePicker:Panel{
  int index=-1;
  public event EventHandler SelectedIndexChanged;
  public ActionButton Standard,Portable;
  public ModePicker(){
   TabStop=false;
   Standard=new ActionButton{Text="Обычная",Tag="mode:0",AccessibleName="Обычная установка OBS",TabIndex=0,Curve=10,Font=new Font("Segoe UI",9,FontStyle.Bold)};
   Portable=new ActionButton{Text="Portable OBS",Tag="mode:1",AccessibleName="Режим Portable OBS",TabIndex=1,Curve=10,Font=new Font("Segoe UI",9,FontStyle.Bold)};
   Standard.Click+=(sender,args)=>SelectedIndex=0;
   Portable.Click+=(sender,args)=>SelectedIndex=1;
   Standard.KeyDown+=(sender,args)=>HandleArrows(args);
   Portable.KeyDown+=(sender,args)=>HandleArrows(args);
   Controls.Add(Standard);Controls.Add(Portable);
  }
  void HandleArrows(KeyEventArgs e){
   if(e.KeyCode==Keys.Left||e.KeyCode==Keys.Right){SelectedIndex=e.KeyCode==Keys.Left?0:1;(index==0?Standard:Portable).Focus();e.Handled=true;e.SuppressKeyPress=true;}
  }
  public int SelectedIndex{get{return index;}set{if(value<0||value>1||value==index)return;index=value;var h=SelectedIndexChanged;if(h!=null)h(this,EventArgs.Empty);}}
  protected override void OnLayout(LayoutEventArgs e){
   base.OnLayout(e);int gap=Math.Max(4,(int)(Font.Size/2));int w=Math.Max(1,(Width-gap)/2);
   Standard.SetBounds(0,0,w,Height);Portable.SetBounds(w+gap,0,Math.Max(1,Width-w-gap),Height);
  }
 }
}
"@
[SuiteSkin.Native]::DpiAware()
function Color([string]$hex){return [System.Drawing.ColorTranslator]::FromHtml($hex)}
$themes=@(
 @{Name='Графит'; Bg='#10171E';Panel='#18252F';Card='#111D26';Text='#F2F9FA';Muted='#B6CAD1';Accent='#5BE5C6';Warn='#FFD38C';Border='#2D414E';Disabled='#293945';DisabledInk='#B2C3CA';Title='#122029';AccentInk='#102B27';Hover='#80F2D8';Down='#42C9AA';Danger='#392A35';DangerText='#FFC5C2';DangerHover='#52343F';SecondaryHover='#263B47'},
 @{Name='Неон';Bg='#151424';Panel='#221E36';Card='#17152A';Text='#F7F1FF';Muted='#CCC0E4';Accent='#BEA3FF';Warn='#FFDA93';Border='#4A3C65';Disabled='#39324E';DisabledInk='#C5B9DA';Title='#211A37';AccentInk='#221337';Hover='#D1BFFF';Down='#A380F0';Danger='#432B47';DangerText='#FFBCD6';DangerHover='#5A3858';SecondaryHover='#373052'},
 @{Name='Рассвет';Bg='#241B1C';Panel='#35282A';Card='#281F22';Text='#FFF4EB';Muted='#E0C8BC';Accent='#FFBC83';Warn='#FFE7AA';Border='#61443E';Disabled='#47373A';DisabledInk='#D7BDB1';Title='#322326';AccentInk='#382017';Hover='#FFCEA7';Down='#E69B67';Danger='#542B35';DangerText='#FFBFC8';DangerHover='#6D3A43';SecondaryHover='#4A3434'}
)
$state.ThemeIndex=0
# Initialise semantic colours before any controls or operation handlers are used.
function BuildPalette($theme){
 $out=@{};foreach($k in @('Bg','Panel','Card','Text','Muted','Accent','Warn','Border','Disabled','Title','DisabledInk','AccentInk','Hover','Down','Danger','DangerText','DangerHover','SecondaryHover')){$out[$k]=Color ([string]$theme[$k])};return $out
}
$state.Palette=BuildPalette $themes[0]
$form=New-Object SuiteSkin.SetupForm
$form.SuspendLayout()
$form.Text='OBS Health Suite | Установщик 1.0.9'
$form.ClientSize=[System.Drawing.Size]::new(800,628)
$form.BackColor=$state.Palette.Bg;$form.ForeColor=$state.Palette.Text;$form.Font=[System.Drawing.Font]::new('Segoe UI',10)
$form.StartPosition='CenterScreen';$form.FormBorderStyle='None';$form.MaximizeBox=$false;$form.MinimizeBox=$false
function Place($control,[int]$x,[int]$y,[int]$w,[int]$h){$control.Location=[Drawing.Point]::new($x,$y);$control.Size=[Drawing.Size]::new($w,$h)}
function Label([string]$text,[int]$x,[int]$y,[int]$w,[int]$h,[float]$size,[string]$role,[bool]$bold){
 $l=New-Object Windows.Forms.Label;$l.Text=$text;Place $l $x $y $w $h
 $l.Tag=$role;$l.ForeColor=$state.Palette.Text;$l.BackColor=[Drawing.Color]::Transparent;$l.AutoEllipsis=$true
 $s=if($bold){[Drawing.FontStyle]::Bold}else{[Drawing.FontStyle]::Regular};$l.Font=[Drawing.Font]::new('Segoe UI',$size,$s)
 $l
}
function Card([int]$x,[int]$y,[int]$w,[int]$h,[string]$role,[int]$radius=18){
 $p=New-Object SuiteSkin.Card;Place $p $x $y $w $h;$p.Tag=$role;$p.Curve=$radius;$p.BackColor=$state.Palette.Panel
 $p
}
function Button([string]$text,[int]$x,[int]$y,[int]$w,[int]$h,[string]$role,[float]$size=10){
 $b=New-Object SuiteSkin.ActionButton;$b.Text=$text;Place $b $x $y $w $h;$b.Tag=$role;$b.Font=[Drawing.Font]::new('Segoe UI',$size,[Drawing.FontStyle]::Bold);$b.AccessibleName=$text
 $b
}
function Field([int]$x,[int]$y,[int]$w,[int]$h){
 $p=Card $x $y $w $h 'field' 10
 $b=New-Object Windows.Forms.TextBox;Place $b 12 10 ($w-24) ($h-17)
 $b.ReadOnly=$true;$b.BackColor=$state.Palette.Card;$b.ForeColor=$state.Palette.Text;$b.BorderStyle='None';$b.Font=[Drawing.Font]::new('Segoe UI',9);$b.Tag='input'
 $p.Controls.Add($b)
 [pscustomobject]@{Panel=$p;Box=$b}
}
$logoStream=[IO.MemoryStream]::new([Convert]::FromBase64String('__LOGO_B64__'))
$logoImage=[Drawing.Image]::FromStream($logoStream)
$iconStream=[IO.MemoryStream]::new([Convert]::FromBase64String('__ICO_B64__'))
$appIcon=[Drawing.Icon]::new($iconStream);$form.Icon=$appIcon
$mark=New-Object Windows.Forms.PictureBox;Place $mark 28 10 46 46;$mark.SizeMode='Zoom';$mark.Image=$logoImage;$mark.Tag='bg';$form.Controls.Add($mark)
$brandTitle=Label 'OBS HEALTH SUITE' 86 7 686 38 19 'text' $true;$form.Controls.Add($brandTitle)
$brandSubtitle=Label 'Две док-панели  •  Плагин 1.0.6  •  Установщик 1.0.9' 88 45 684 22 10 'muted' $false;$form.Controls.Add($brandSubtitle)

$form.Controls.Add((Label 'ОФОРМЛЕНИЕ' 28 79 130 24 10 'muted' $true))
$themeButtons=@()
for($i=0;$i -lt $themes.Count;$i++){
 $tb=Button $themes[$i].Name (167+$i*203) 73 191 36 "theme:$i" 10
 $themeButtons+=,$tb;$form.Controls.Add($tb)
}
$card=Card 28 115 744 222 'panel' 18
$card.Controls.Add((Label '01  /  ВЫБОР OBS' 18 13 300 24 10 'muted' $true))
$found=Label 'Поиск OBS…' 18 39 708 28 15 'status' $true;$card.Controls.Add($found)
$exeField=Field 18 73 530 42;$exeBox=$exeField.Box;$exeBox.AccessibleName='Путь к OBS Studio';$card.Controls.Add($exeField.Panel)
$browse=Button 'Обзор…' 560 73 166 42 'secondary' 10;$card.Controls.Add($browse)
$card.Controls.Add((Label 'Режим установки' 18 124 244 22 10 'muted' $false))
$card.Controls.Add((Label 'Путь нового плагина' 280 124 446 22 10 'muted' $false))
$modeField=Card 18 148 244 42 'field' 10
$mode=New-Object SuiteSkin.ModePicker;Place $mode 5 5 234 32;$mode.BackColor=$state.Palette.Card;$mode.Tag='input';$mode.AccessibleName='Режим установки OBS';$mode.SelectedIndex=0
$modeField.Controls.Add($mode);$card.Controls.Add($modeField)
$targetField=Field 280 148 446 42;$targetBox=$targetField.Box;$targetBox.AccessibleName='Путь DLL плагина';$card.Controls.Add($targetField.Panel)
$modeStatus=Label 'Проверка совместимости…' 18 197 708 23 10 'status' $false;$card.Controls.Add($modeStatus)
$form.Controls.Add($card)
$progressCard=Card 28 347 744 150 'panel' 18
$progressCard.Controls.Add((Label '02  /  УСТАНОВКА' 18 12 330 25 10 'muted' $true))
$percent=Label '0%' 638 12 88 25 11 'accent' $true;$percent.TextAlign='MiddleRight';$progressCard.Controls.Add($percent)
$barTrack=Card 18 43 708 10 'track' 5
$barFill=Card 0 0 0 10 'fill' 5;$barTrack.Controls.Add($barFill);$progressCard.Controls.Add($barTrack)
$actionStatus=Label 'Подготовка установки' 18 62 708 27 12 'status' $true;$progressCard.Controls.Add($actionStatus)
$detailField=Card 18 95 708 43 'field' 10
$details=New-Object Windows.Forms.TextBox;Place $details 10 6 654 31;$details.Multiline=$true;$details.ScrollBars='None';$details.ReadOnly=$true;$details.BorderStyle='None';$details.Font=[Drawing.Font]::new('Segoe UI',9);$details.Tag='input';$details.AccessibleName='Подробности проверки';$detailField.Controls.Add($details);$progressCard.Controls.Add($detailField)
$scrollUp=Button '▲' 670 3 28 17 'secondary' 7;$scrollUp.Curve=6;$scrollUp.AccessibleName='Прокрутить подробности вверх'
$scrollDown=Button '▼' 670 23 28 17 'secondary' 7;$scrollDown.Curve=6;$scrollDown.AccessibleName='Прокрутить подробности вниз'
$scrollUp.Add_Click({[SuiteSkin.Native]::ScrollDetails($details.Handle,0)})
$scrollDown.Add_Click({[SuiteSkin.Native]::ScrollDetails($details.Handle,1)})
$detailField.Controls.Add($scrollUp);$detailField.Controls.Add($scrollDown)
$details.Add_MouseWheel({param($sender,$event)if($event.Delta -gt 0){[SuiteSkin.Native]::ScrollDetails($details.Handle,0)}else{[SuiteSkin.Native]::ScrollDetails($details.Handle,1)}})
$form.Controls.Add($progressCard)
$primary=Button 'Установить' 28 507 460 48 'primary' 12;$primary.Enabled=$false;$form.Controls.Add($primary)
$remove=Button 'Удалить плагин' 500 507 272 48 'danger' 11;$remove.Enabled=$false;$form.Controls.Add($remove)
$form.Controls.Add((Label 'Локальная установка • без сетевой загрузки' 28 562 550 22 9 'muted' $false))
$credit=Label 'by SHADNI' 624 562 148 22 10 'muted' $true;$credit.TextAlign='MiddleRight';$form.Controls.Add($credit)
foreach($top in $form.Controls){$top.Top+=34}
$titleBar=New-Object Windows.Forms.Panel;Place $titleBar 0 0 800 34;$titleBar.Tag='title';$titleBar.TabStop=$false
$titleText=Label 'OBS Health Suite  |  Установщик' 20 7 564 22 10 'caption' $true;$titleBar.Controls.Add($titleText)
$pill=Card 602 4 132 26 'panel' 10
$badgeLabel=Label 'OBS 33.0.3 / x64' 5 2 122 22 9 'accent' $true;$badgeLabel.TextAlign='MiddleCenter';$pill.Controls.Add($badgeLabel);$titleBar.Controls.Add($pill)
$closeWindow=Button '×' 746 3 44 28 'close' 14;$closeWindow.Curve=9;$closeWindow.CloseGlyph=$true;$closeWindow.AccessibleName='Закрыть установщик';$closeWindow.TabIndex=0;$titleBar.Controls.Add($closeWindow)
$captionTip=New-Object Windows.Forms.ToolTip;$captionTip.SetToolTip($closeWindow,'Закрыть установщик')
$closeWindow.Add_Click({$form.Close()})
$dragCaption={param($sender,$event)if($event.Button -eq [Windows.Forms.MouseButtons]::Left){[SuiteSkin.Native]::StartDrag($form.Handle)}}
$titleBar.Add_MouseDown($dragCaption);$titleText.Add_MouseDown($dragCaption)
$form.Controls.Add($titleBar);$titleBar.BringToFront()
$titleBar.TabIndex=8
$form.AcceptButton=$primary
# Accessible, predictable tab order; grouped fields allow navigation by keyboard.
for($i=0;$i -lt $themeButtons.Count;$i++){ $themeButtons[$i].TabIndex=$i }
$card.TabIndex=4;$exeField.Panel.TabIndex=0;$exeBox.TabIndex=0;$browse.TabIndex=1;$modeField.TabIndex=2;$mode.TabIndex=0;$targetField.Panel.TabIndex=3;$targetBox.TabIndex=0
$progressCard.TabIndex=5;$detailField.TabIndex=0;$details.TabIndex=0;$primary.TabIndex=6;$remove.TabIndex=7
function ApplyTheme([int]$index){
 if($index -lt 0 -or $index -ge $themes.Count){return}
 $old=$state.Palette;$p=BuildPalette $themes[$index];$state.ThemeIndex=$index;$state.Palette=$p
 $t=$p.Text;$a=$p.Accent;$b=$p.Border;$d=$p.Disabled;$dInk=$p.DisabledInk;$accentInk=$p.AccentInk;$secondaryHover=$p.SecondaryHover
 $form.SuspendLayout()
 try{
  $form.BackColor=$p.Bg;$form.ForeColor=$p.Text
  $queue=New-Object 'System.Collections.Generic.Queue[System.Windows.Forms.Control]'
  foreach($c in $form.Controls){$queue.Enqueue($c)}
  while($queue.Count){
   $c=$queue.Dequeue();$role=[string]$c.Tag
   if($c -is [SuiteSkin.ActionButton]){
    if($role -eq 'primary'){$c.Palette($a,$p.Hover,$p.Down,$d,$accentInk,$dInk,[Drawing.Color]::Transparent,$accentInk)}
    elseif($role -eq 'danger'){$c.Palette($p.Danger,$p.DangerHover,$p.Danger,$d,$p.DangerText,$dInk,$b,$a)}
    elseif($role -eq 'close'){$c.Palette($p.Title,$p.DangerHover,$p.Danger,$d,$t,$dInk,[Drawing.Color]::Transparent,$a)}
    elseif($role -eq "mode:$($mode.SelectedIndex)" -or $role -eq "theme:$index"){$c.Palette($p.Panel,$secondaryHover,$p.Card,$d,$a,$dInk,$a,$a)}
    else{$c.Palette($p.Card,$secondaryHover,$p.Panel,$d,$t,$dInk,$b,$a)}
   }elseif($c -is [SuiteSkin.Card]){
    switch($role){'field'{$c.BackColor=$p.Card;$c.Edge=$b};'track'{$c.BackColor=$b;$c.Edge=[Drawing.Color]::Transparent};'fill'{$c.BackColor=$a;$c.Edge=[Drawing.Color]::Transparent};default{$c.BackColor=$p.Panel;$c.Edge=$b}}
   }elseif($role -eq 'title'){$c.BackColor=$p.Title}
   elseif($role -eq 'caption'){$c.ForeColor=$t}
   elseif($role -eq 'input'){$c.BackColor=$p.Card;$c.ForeColor=$t}
   elseif($role -eq 'bg'){$c.BackColor=$p.Bg}
   elseif($role -eq 'accent'){$c.ForeColor=$a}
   elseif($role -eq 'muted'){$c.ForeColor=$p.Muted}
   elseif($role -eq 'status'){
    if($c.ForeColor.ToArgb() -eq $old.Accent.ToArgb()){$c.ForeColor=$a}
    elseif($c.ForeColor.ToArgb() -eq $old.Warn.ToArgb()){$c.ForeColor=$p.Warn}
    elseif($c.ForeColor.ToArgb() -eq $old.Muted.ToArgb()){$c.ForeColor=$p.Muted}
    else{$c.ForeColor=$t}
   }else{$c.ForeColor=$t}
   $c.Invalidate();foreach($child in $c.Controls){$queue.Enqueue($child)}
  }
  if($form.IsHandleCreated){$null=[SuiteSkin.Native]::Caption($form.Handle,$p.Title,$p.Text,$p.Border)}
 }finally{$form.ResumeLayout($true);$form.Invalidate($true);$form.Refresh()}
}
foreach($tb in $themeButtons){$tb.Add_Click({param($sender,$event) ApplyTheme ([int](([string]$sender.Tag).Split(':')[1]))})}
$form.Add_HandleCreated({$null=[SuiteSkin.Native]::Caption($form.Handle,$state.Palette.Title,$state.Palette.Text,$state.Palette.Border)})
ApplyTheme 0
$form.AutoScaleDimensions=[Drawing.SizeF]::new(96,96)
$form.AutoScaleMode=[Windows.Forms.AutoScaleMode]::Dpi
$form.ResumeLayout($true)
$form.PerformAutoScale()
# Keep all controls accessible at unusually high scaling on a small monitor.
$form.Add_Shown({
 $wa=[Windows.Forms.Screen]::FromControl($form).WorkingArea
 $old=$form.ClientSize
 $availableW=[Math]::Max(300,$wa.Width-36-($form.Width-$old.Width))
 $availableH=[Math]::Max(280,$wa.Height-36-($form.Height-$old.Height))
 if($old.Width -gt $availableW -or $old.Height -gt $availableH){
  $form.AutoScroll=$true;$form.AutoScrollMinSize=$old
  $form.ClientSize=[Drawing.Size]::new([Math]::Min($old.Width,$availableW),[Math]::Min($old.Height,$availableH))
 }
})
function RefreshUI {
    if($state.Busy -or $state.Complete){return}
    $primary.Enabled=$false;$remove.Enabled=$false;$state.LegacySnapshot=@();$state.RemoveKind='none';$remove.Text='Удалить Suite'
    $exeBox.Text=if($state.ObsExe){$state.ObsExe}else{'Не найдено'}
    try{
        if(-not $state.ObsExe -and $state.DiscoveryNote){throw $state.DiscoveryNote}
        $v=ValidateObs $state.ObsExe;$t=ResolveTarget $v $mode.SelectedIndex;$state.Target=$t
        $old=@(SuiteFindOriginalPlugins $v.Root $mode.SelectedIndex);$state.LegacySnapshot=$old
        $targetBox.Text=$t.Path;$found.Text=('OBS Studio '+$v.Version+'  /  x64')
        $found.ForeColor=$state.Palette.Accent
        if(@(RunningObs).Count -gt 0){
            $modeStatus.Text='OBS открыт. Закройте его полностью, чтобы продолжить.';$modeStatus.ForeColor=$state.Palette.Warn
            $actionStatus.Text='Ожидается закрытие OBS';$actionStatus.ForeColor=$state.Palette.Warn
            $details.Text='Установщик не завершает OBS и не меняет его настройки.'
        }elseif($old.Count){
            $unknown=@($old|Where-Object {!$_.Known});$primary.Enabled=$false
            if(!$unknown.Count){
                $remove.Text='Удалить старые плагины';$remove.Enabled=$true;$state.RemoveKind='legacy'
                $modeStatus.Text='Найдены отдельные плагины: '+$old.Count+'. Можно безопасно удалить их кнопкой.'
                $actionStatus.Text='Сначала удалите старые DLL'
                $details.Text=($old|ForEach-Object {$_.Path}) -join [Environment]::NewLine
            }else{
                $modeStatus.Text='Есть DLL с неизвестным хешем. Автоматическое удаление отключено.'
                $actionStatus.Text='Установка заблокирована: неизвестная версия'
                $details.Text=($unknown|ForEach-Object {$_.Path+' — SHA256 '+$_.SHA}) -join [Environment]::NewLine
                if($t.Exists){$remove.Enabled=$true;$state.RemoveKind='suite'}
            }
            $modeStatus.ForeColor=$state.Palette.Warn;$actionStatus.ForeColor=$state.Palette.Warn
        }else{
            $modeStatus.Text=if($t.Exists -and $t.SHA -eq $NewSHA){'Версия плагина 1.0.6 уже установлена'}elseif($t.Exists -and $t.SHA -eq $PreviousLocalSuite106SHA){'Найдена локальная 1.0.6 • обновление с резервной копией'}elseif($t.Exists -and $t.SHA -eq $PreviousSuite105SHA){'Найдена 1.0.5 • обновление с резервной копией'}elseif($t.Exists -and $t.SHA -eq $PreviousSuite104SHA){'Найдена 1.0.4 • обновление с резервной копией'}elseif($t.Exists -and $t.SHA -eq $PreviousSuite103SHA){'Найдена 1.0.3 • обновление с резервной копией'}elseif($t.Exists -and $t.SHA -eq $PreviousSuite102SHA){'Найдена 1.0.2 • обновление с резервной копией'}elseif($t.Exists -and $t.SHA -eq $PreviousSuite101SHA){'Найдена 1.0.1 • обновление с резервной копией'}elseif($t.Exists){'Найдена 1.0.0 • обновление с резервной копией'}else{'Новая установка • для OBS 33.0.3'}
            $modeStatus.ForeColor=$state.Palette.Accent;$primary.Enabled=$true;$remove.Enabled=$t.Exists
            $state.RemoveKind=if($t.Exists){'suite'}else{'none'};$primary.Text=if($t.Exists){'Установить / обновить'}else{'Установить'}
            if($state.LastLegacyBackup -and $state.LastLegacyTarget -ieq $v.Root){
                $actionStatus.Text='Старые DLL удалены. Можно устанавливать Suite.';$actionStatus.ForeColor=$state.Palette.Accent
                $details.Text='Резервная копия и инструкция восстановления: '+$state.LastLegacyBackup;$percent.Text='100%';$barFill.Width=$barTrack.Width
            }else{
                $actionStatus.Text=if($t.Exists){'Готово к обновлению или удалению'}else{'Готово к установке'};$actionStatus.ForeColor=$state.Palette.Text
                $details.Text=if($t.Exists){'Перед изменением DLL сохраняется проверенная резервная копия. Другие плагины и сцены не затрагиваются.'}else{'Устанавливается только obs-health-suite.dll. Настройки OBS не изменяются.'}
            }
        }
        $remove.AccessibleName=$remove.Text;$primary.AccessibleName=$primary.Text
    }catch{$state.Target=$null;$found.Text='Нужна проверка пути OBS';$found.ForeColor=$state.Palette.Warn;$targetBox.Text='';$modeStatus.Text=$_.Exception.Message;$modeStatus.ForeColor=$state.Palette.Warn;$actionStatus.Text='Операции заблокированы';$actionStatus.ForeColor=$state.Palette.Warn;$details.Text=$_.Exception.Message}
}
$browse.Add_Click({SelectObs;RefreshUI})
$mode.Add_SelectedIndexChanged({RefreshUI;ApplyTheme $state.ThemeIndex})
$primary.Add_Click({
    if($state.Complete){$form.Close();return}
    if($state.Busy){return}
    $state.Busy=$true;$primary.Enabled=$false;$remove.Enabled=$false;$browse.Enabled=$false;$mode.Enabled=$false
    try{Operation $false}finally{
        $state.Busy=$false;$browse.Enabled=-not $state.Complete;$mode.Enabled=-not $state.Complete
        if($state.ExitRequested){$state.Busy=$false;$form.Close()}elseif($state.Complete){$primary.Enabled=$true}else{RefreshUI}
    }
})
$remove.Add_Click({
    if($state.Busy -or $state.Complete){return}
    $state.Busy=$true;$primary.Enabled=$false;$remove.Enabled=$false;$browse.Enabled=$false;$mode.Enabled=$false
    try{Operation $true}finally{
        $state.Busy=$false;$browse.Enabled=-not $state.Complete;$mode.Enabled=-not $state.Complete
        if($state.ExitRequested){$state.Busy=$false;$form.Close()}elseif($state.Complete){$primary.Enabled=$true}else{RefreshUI}
    }
})
$form.Add_FormClosing({param($sender,$event);if($state.Busy){$event.Cancel=$true}})
$timer=New-Object System.Windows.Forms.Timer;$timer.Interval=1200
$timer.Add_Tick({if(-not $state.Busy -and -not $state.Complete){$nowRunning=(@(RunningObs).Count -gt 0);if($nowRunning -ne $state.LastRunning){$state.LastRunning=$nowRunning;RefreshUI}}})
$state.ObsExe=FindObs
AutoMode;RefreshUI
$state.LastRunning=(@(RunningObs).Count -gt 0)
$timer.Start()
try{[void]$form.ShowDialog()}finally{$timer.Stop();$timer.Dispose();$form.Dispose();$logoImage.Dispose();$logoStream.Dispose();$appIcon.Dispose();$iconStream.Dispose()}



