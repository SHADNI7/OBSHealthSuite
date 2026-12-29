$timer.Stop()
$form.StartPosition='Manual';$form.Location=[Drawing.Point]::new(-20000,-20000);$form.ShowInTaskbar=$false;$form.PreventActivation=$true
$form.Show();[Windows.Forms.Application]::DoEvents();$form.PerformLayout()
function Assert($truth,[string]$message){if(!$truth){throw $message}}
function RenderPreview([string]$name){
 $form.PerformLayout();$bmp=New-Object Drawing.Bitmap($form.Width,$form.Height)
 try{$form.DrawToBitmap($bmp,[Drawing.Rectangle]::new(0,0,$form.Width,$form.Height));$bmp.Save((Join-Path $qaDir ("previews/"+$name+".png")),[Drawing.Imaging.ImageFormat]::Png)
     return @($bmp.GetPixel(10,70).ToArgb(),$bmp.GetPixel(54,365).ToArgb(),$bmp.GetPixel(10,10).ToArgb(),$bmp.GetPixel(145,760).ToArgb())
 }finally{$bmp.Dispose()}
}
# Actual rendered source form; explicit isolated bitmap/geometry scales for
# extra 100/150% cases without changing anyone's Windows display settings.
function TestHeader([int]$dpi){
 Assert ($pill.Parent -eq $titleBar) 'Badge not in titlebar'
 Assert ($titleText.Right -lt $pill.Left -and $pill.Right -lt $closeWindow.Left) 'Caption/badge/close overlap'
 Assert ($pill.Bottom -le $titleBar.Height -and $closeWindow.Bottom -le $titleBar.Height) 'Titlebar clipping'
 Assert ($brandTitle.Top -ge $titleBar.Bottom -and $brandSubtitle.Top -ge $brandTitle.Bottom-2) 'Brand overlap'
 Assert ($brandSubtitle.Bottom -lt $themeButtons[0].Top -and $themeButtons[0].Bottom -lt $card.Top) 'Header spacing'
 Assert ($progressCard.Top -gt $card.Bottom -and $primary.Top -gt $progressCard.Bottom -and $credit.Bottom -le $form.ClientSize.Height) 'Card/footer overlap'
 foreach($label in @($titleText,$badgeLabel,$brandTitle,$brandSubtitle)){
  $measure=[Windows.Forms.TextRenderer]::MeasureText($label.Text,$label.Font)
  Assert ($measure.Width -le $label.Width+2 -and $measure.Height -le $label.Height+2) ('Clipped label: '+$label.Text+' size '+$measure.ToString()+' bounds '+$label.Size.ToString())
 }
 $null=$closeWindow.GetType().GetMethod('OnMouseEnter',[Reflection.BindingFlags]'Instance,NonPublic').Invoke($closeWindow,@([EventArgs]::Empty))
 $form.Refresh();[Windows.Forms.Application]::DoEvents();$bmp=New-Object Drawing.Bitmap($form.Width,$form.Height)
 try{
  $bmp.SetResolution($dpi,$dpi);$form.DrawToBitmap($bmp,[Drawing.Rectangle]::new(0,0,$form.Width,$form.Height))
  $bmp.Save((Join-Path $qaDir ("previews/after-hover-$dpi.png")),[Drawing.Imaging.ImageFormat]::Png)
  $points=New-Object 'System.Collections.Generic.List[Drawing.Point]'
  $left=$titleBar.Left+$closeWindow.Left;$top=$titleBar.Top+$closeWindow.Top
  for($y=3;$y -lt $closeWindow.Height-3;$y++){for($x=5;$x -lt $closeWindow.Width-5;$x++){
   $c=$bmp.GetPixel($left+$x,$top+$y);if($c.R -gt 180 -and $c.G -gt 180 -and $c.B -gt 180){$points.Add([Drawing.Point]::new($x,$y))}
  }}
  Assert ($points.Count -gt 8) 'X glyph missing'
  $xs=$points|ForEach-Object {$_.X}|Measure-Object -Minimum -Maximum;$ys=$points|ForEach-Object {$_.Y}|Measure-Object -Minimum -Maximum
  $cx=($xs.Minimum+$xs.Maximum)/2;$cy=($ys.Minimum+$ys.Maximum)/2
  Assert ([Math]::Abs($cx-($closeWindow.Width-1)/2) -le 1.5 -and [Math]::Abs($cy-($closeWindow.Height-1)/2) -le 1.5) "X not centred ($cx,$cy) vs ($($closeWindow.Width),$($closeWindow.Height))"
  Write-Output "PASS compact header $dpi DPI, centered hover X ($cx,$cy), size $($form.ClientSize), titlebar badge $($pill.Bounds)"
 }finally{$bmp.Dispose();$null=$closeWindow.GetType().GetMethod('OnMouseLeave',[Reflection.BindingFlags]'Instance,NonPublic').Invoke($closeWindow,@([EventArgs]::Empty))}
}
if($env:SUITE_QA_LAYOUT_DPI){
 try{
  $targetDpi=[int]$env:SUITE_QA_LAYOUT_DPI;$actual=[int][Math]::Round($form.CreateGraphics().DpiX);$ratio=$targetDpi/[double]$actual
  if([Math]::Abs($ratio-1) -gt .005){
   $q=New-Object 'System.Collections.Generic.Queue[System.Windows.Forms.Control]';foreach($c in $form.Controls){$q.Enqueue($c)};$all=@()
   while($q.Count){$c=$q.Dequeue();$all+=,[pscustomobject]@{C=$c;B=$c.Bounds;F=$c.Font};foreach($child in $c.Controls){$q.Enqueue($child)}}
   $form.AutoScaleMode=[Windows.Forms.AutoScaleMode]::None;$size=$form.ClientSize;$form.ClientSize=[Drawing.Size]::new([int][Math]::Round($size.Width*$ratio),[int][Math]::Round($size.Height*$ratio))
   foreach($v in $all){$c=$v.C;$b=$v.B;$f=$v.F;$c.SetBounds([int][Math]::Round($b.X*$ratio),[int][Math]::Round($b.Y*$ratio),[int][Math]::Round($b.Width*$ratio),[int][Math]::Round($b.Height*$ratio));$c.Font=[Drawing.Font]::new($f.FontFamily,[float]($f.Size*$ratio),$f.Style,$f.Unit)}
   $form.PerformLayout();[Windows.Forms.Application]::DoEvents()
  }
  TestHeader $targetDpi
 }finally{$timer.Dispose();$form.Dispose();$logoImage.Dispose();$logoStream.Dispose();$appIcon.Dispose();$iconStream.Dispose()}
 return
}
TestHeader ([int][Math]::Round($form.CreateGraphics().DpiX))
$qaState=[pscustomobject]@{Confirm=$false;Message='';Notifications=@();Warn=$false}
function ConfirmRemoval([string]$message,[string]$title){$qaState.Message=$message;return $qaState.Confirm}
function NotifyUser([string]$message,[bool]$warning){$qaState.Notifications+=,$message;$qaState.Warn=$warning}
try{
 Assert ($mode.SelectedIndex -eq 1) 'Portable detection failed'
 Assert ($state.LegacySnapshot.Count -eq 2) ('Expected two old modules, current status '+$details.Text)
 Assert (!$primary.Enabled -and $remove.Enabled -and $state.RemoveKind -eq 'legacy') 'Legacy UI must enable removal and disable install'
 Assert ($form.AcceptButton -eq $primary) 'Default keyboard action invalid'
 $photos=@()
 foreach($i in @(0,1,2,0)){
   $themeButtons[$i].PerformClick();[Windows.Forms.Application]::DoEvents()
   $expected=BuildPalette $themes[$i]
   Assert ($state.ThemeIndex -eq $i) 'Actual theme button did not update state'
   Assert ($form.BackColor.ToArgb() -eq $expected.Bg.ToArgb()) 'Form background did not switch'
   Assert ($card.BackColor.ToArgb() -eq $expected.Panel.ToArgb()) 'Card did not switch'
   Assert ($progressCard.BackColor.ToArgb() -eq $expected.Panel.ToArgb()) 'Progress card did not switch'
   Assert ($exeBox.BackColor.ToArgb() -eq $expected.Card.ToArgb()) 'Input did not switch'
   Assert ($details.ForeColor.ToArgb() -eq $expected.Text.ToArgb()) 'Text did not switch'
   Assert ($primary.Fill.ToArgb() -eq $expected.Accent.ToArgb()) 'Primary did not switch'
   Assert ($remove.Fill.ToArgb() -eq $expected.Danger.ToArgb()) 'Remove did not switch'
   Assert ($primary.DisabledFill.ToArgb() -eq $expected.Disabled.ToArgb()) 'Disabled colour did not switch'
   Assert ($barTrack.BackColor.ToArgb() -eq $expected.Border.ToArgb() -and $barFill.BackColor.ToArgb() -eq $expected.Accent.ToArgb()) 'Progress did not switch'
   Assert ($titleBar.BackColor.ToArgb() -eq $expected.Title.ToArgb()) 'Title did not switch'
   Assert ($themeButtons[$i].Border.ToArgb() -eq $expected.Accent.ToArgb()) 'Selected theme not highlighted'
   Assert ($mode.Portable.Border.ToArgb() -eq $expected.Accent.ToArgb()) 'Mode not highlighted'
   Assert ($actionStatus.ForeColor.ToArgb() -eq $expected.Warn.ToArgb()) 'Warnings did not preserve role'
   Assert ($details.ScrollBars -eq [Windows.Forms.ScrollBars]::None) 'Native scrollbar still present'
   $px=RenderPreview ("click-theme-"+$i);$photos+=,($px -join ',')
   Write-Output ("PASS actual theme button {0}, pixels {1}" -f $themes[$i].Name,($px -join ','))
 }
 Assert ($photos[0] -ne $photos[1] -and $photos[1] -ne $photos[2] -and $photos[0] -eq $photos[3]) 'Pixel comparisons not stable/different'
 $fixtureRoot=Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $state.ObsExe))
 $before=@($state.LegacySnapshot)
 # Actual user-facing removal button with cancellation, then confirmations.
 $qaState.Confirm=$false;$remove.PerformClick();[Windows.Forms.Application]::DoEvents()
 Assert (SuiteSameOriginals $before @(SuiteFindOriginalPlugins $fixtureRoot 1)) 'Cancelled action changed files'
 Assert ($qaState.Message.Contains($before[0].Path) -and $qaState.Message.Contains($before[1].Path)) 'Confirmation omitted exact paths'
 $qaState.Confirm=$true;$remove.PerformClick();[Windows.Forms.Application]::DoEvents()
 Assert (!$qaState.Warn) ('Remove failed: '+($qaState.Notifications -join '; '))
 Assert (@(SuiteFindOriginalPlugins $fixtureRoot 1).Count -eq 0) 'Actual remove button did not clear old plugins'
 Assert ($primary.Enabled -and !$remove.Enabled -and !$state.Complete) 'Install not re-enabled after old cleanup'
 Assert (Test-Path -LiteralPath $state.LastLegacyBackup) 'Backup location missing'
 $manifest=Get-Content -LiteralPath (Join-Path $state.LastLegacyBackup 'restore-info.json') -Raw -Encoding UTF8|ConvertFrom-Json
 Assert ($manifest.Files.Count -eq 2) 'Backup manifest incomplete'
 foreach($entry in $manifest.Files){
  Assert (!(Test-Path -LiteralPath $entry.Path)) 'Old DLL still at original path'
  Assert ((Get-FileHash -LiteralPath (Join-Path $state.LastLegacyBackup $entry.Backup)).Hash.ToLowerInvariant() -eq $entry.SHA256) 'Backup SHA mismatch'
 }
 Assert ([IO.File]::ReadAllText((Join-Path $fixtureRoot 'obs-plugins/64bit/unrelated.dll')) -eq 'DO NOT TOUCH') 'Unrelated DLL mutated'
 Assert ([IO.File]::ReadAllText((Join-Path $fixtureRoot 'config/obs-studio/plugin_config/stream-health-hud/settings.json')) -eq '{"keep":true}') 'Plugin settings mutated'
 Assert ([IO.File]::ReadAllText((Join-Path $fixtureRoot 'config/obs-studio/basic/scenes/keep.json')) -eq '{"scenes":["keep"]}') 'Scene file mutated'
 $null=RenderPreview 'after-removal'
 Write-Output 'PASS actual remove button cancellation + confirmed two-module cleanup; exact verified backups, unrelated/settings/scenes intact, Install re-enabled'
 $primary.PerformClick();[Windows.Forms.Application]::DoEvents()
 Assert (!$qaState.Warn -and $state.Complete) ('Actual install failed: '+($qaState.Notifications -join '; '))
 $target=ResolveTarget (ValidateObs $state.ObsExe) 1
 Assert ($target.Exists -and $target.SHA -eq $NewSHA) 'Suite install not verified'
 # Reopen state only for isolated harness; actual install action has completed.
 # Exercise actual upgrade 1.0.5 -> 1.0.6; fixture only. Verify restore receipt.
 $oldBytes=[IO.File]::ReadAllBytes((Join-Path $fixtureRoot 'previous-suite.dll'))
 Assert ((HudHash $oldBytes) -eq $PreviousSuite105SHA) 'Wrong old Suite fixture'
 [IO.File]::WriteAllBytes($target.Path,$oldBytes)
 $state.Complete=$false;RefreshUI
 Assert ($state.Target.SHA -eq $PreviousSuite105SHA -and $primary.Enabled) 'Old Suite cannot update'
 $primary.PerformClick();[Windows.Forms.Application]::DoEvents()
 Assert (!$qaState.Warn -and (ResolveTarget (ValidateObs $state.ObsExe) 1).SHA -eq $NewSHA) 'Update 1.0.5 -> 1.0.6 failed'
 $copies=@(Get-ChildItem -LiteralPath (Join-Path $LocalData 'OBSHealthSuite/InstallerBackups') -File -Recurse -Filter 'obs-health-suite.dll')
 Assert (@($copies|Where-Object {(Get-FileHash -LiteralPath $_.FullName).Hash.ToLowerInvariant() -eq $PreviousSuite105SHA}).Count -gt 0) 'Original Suite upgrade backup missing'
 Write-Output 'PASS actual UI upgrade of exact Suite 1.0.5 to 1.0.6, original SHA backup retained'
 $state.Complete=$false;RefreshUI
 Assert ($primary.Enabled -and $remove.Enabled -and $state.RemoveKind -eq 'suite') 'Installed UI is wrong'
 $primary.PerformClick();[Windows.Forms.Application]::DoEvents()
 Assert (!$qaState.Warn -and (ResolveTarget (ValidateObs $state.ObsExe) 1).SHA -eq $NewSHA) 'Installed Suite update failed'
 $state.Complete=$false;RefreshUI;$remove.PerformClick();[Windows.Forms.Application]::DoEvents()
 Assert (!$qaState.Warn -and !(ResolveTarget (ValidateObs $state.ObsExe) 1).Exists) 'Suite removal failed'
 Write-Output 'PASS actual installation, idempotent update, separate Suite removal'
}finally{$timer.Dispose();$form.Dispose();$logoImage.Dispose();$logoStream.Dispose();$appIcon.Dispose();$iconStream.Dispose()}