# Only for this branch: goes through the installer's pages like a person and prints a picture of each into the log.
param([string]$Version)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices; using System.Text;
public static class W {
  public struct R { public int L, T, Rt, B; }
  public delegate bool Each(IntPtr w, IntPtr p);
  [DllImport("user32")] public static extern bool EnumWindows(Each e, IntPtr p);
  [DllImport("user32")] public static extern bool IsWindowVisible(IntPtr w);
  [DllImport("user32", CharSet = CharSet.Unicode)] public static extern int GetWindowText(IntPtr w, StringBuilder s, int n);
  [DllImport("user32")] public static extern bool SetForegroundWindow(IntPtr w);
  [DllImport("user32")] public static extern IntPtr GetForegroundWindow();
  [DllImport("dwmapi")] public static extern int DwmGetWindowAttribute(IntPtr w, int a, out R r, int n);
  [DllImport("user32")] public static extern bool GetWindowRect(IntPtr w, out R r);
  public static IntPtr Find(string part) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((w, p) => { var s = new StringBuilder(300); GetWindowText(w, s, 300); if (IsWindowVisible(w) && s.ToString().Contains(part)) { found = w; return false; } return true; }, IntPtr.Zero);
    return found;
  }
}
'@
function Await([string]$title) { for ($i = 0; $i -lt 60; $i++) { $w = [W]::Find($title); if ($w -ne [IntPtr]::Zero) { return $w }; Start-Sleep -Milliseconds 300 }; throw "no window: $title" }
function Shot([string]$name, $w) {
  Start-Sleep -Milliseconds 900
  $r = New-Object W+R; if ([W]::DwmGetWindowAttribute($w, 9, [ref]$r, 16) -ne 0) { [W]::GetWindowRect($w, [ref]$r) | Out-Null }
  $bitmap = New-Object System.Drawing.Bitmap ($r.Rt - $r.L), ($r.B - $r.T)
  $g = [System.Drawing.Graphics]::FromImage($bitmap); $g.CopyFromScreen($r.L, $r.T, 0, 0, $bitmap.Size)
  $m = New-Object IO.MemoryStream; $bitmap.Save($m, [System.Drawing.Imaging.ImageFormat]::Png)
  $text = [Convert]::ToBase64String($m.ToArray()); Write-Host "PICTURE $name $($bitmap.Width) $($bitmap.Height) $($text.Length)"
  for ($i = 0; $i -lt $text.Length; $i += 4000) { Write-Host ("PIC " + $text.Substring($i, [Math]::Min(4000, $text.Length - $i))) }
  Write-Host "PICTUREEND $name"
}
function Press($w, [string]$keys) { [W]::SetForegroundWindow($w) | Out-Null; Start-Sleep -Milliseconds 200; [System.Windows.Forms.SendKeys]::SendWait($keys) }
$installer = "Jousimies-$Version-Windows-Installer.exe"
$p = Start-Process $installer -PassThru
$w = Await 'Setup - Jousimies'
Shot 'welcome' $w
Press $w '{ENTER}'; Shot 'parts' $w
# tick the plugin for an FL Studio in another folder to see its page
Press $w '{DOWN}{DOWN}{DOWN} '; Shot 'parts-other' $w
Press $w '{ENTER}'; Shot 'other' $w
Press $w '%b'; Start-Sleep -Milliseconds 300; Press $w '{DOWN}{DOWN}{DOWN} '; Press $w '{ENTER}'; Shot 'ready' $w
Add-Type -Namespace Win -Name Kernel -MemberDefinition '[DllImport("kernel32", CharSet = CharSet.Unicode)] public static extern IntPtr LoadLibraryEx(string name, IntPtr file, uint flags); [DllImport("kernel32")] public static extern bool FreeLibrary(IntPtr module);'
$dll = "$env:ProgramFiles\Image-Line\FL Studio 2026\Plugins\Fruity\Generators\Jousimies\Jousimies_x64.dll"
New-Item -ItemType Directory -Force (Split-Path $dll) | Out-Null; Copy-Item "Jousimies-$Version-Windows\FL Studio\Jousimies\Jousimies_x64.dll" $dll
$held = [Win.Kernel]::LoadLibraryEx($dll, [IntPtr]::Zero, 1)
Press $w '%i'; Start-Sleep -Milliseconds 700
$front = [W]::GetForegroundWindow(); Shot 'in-use' $front
[Win.Kernel]::FreeLibrary($held) | Out-Null
Press $front '%r'
Start-Sleep -Seconds 6; Shot 'finished' $w
Press $w '%f'; $p.WaitForExit(20000) | Out-Null
$u = Start-Process "$env:ProgramFiles\Jousimies\unins000.exe" -PassThru
$q = Await 'Jousimies Uninstall'; Shot 'remove' $q
Press $q '%y'; Start-Sleep -Seconds 4; $q = [W]::GetForegroundWindow(); Shot 'removed' $q; Press $q '{ENTER}'
