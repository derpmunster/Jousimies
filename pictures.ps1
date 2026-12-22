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
# As most computers are: one FL Studio, where it goes by itself
foreach ($folder in "$env:ProgramFiles\Image-Line\FL Studio 21", "$env:ProgramFiles\Image-Line\FL Studio 20", 'C:\Music\FL Studio 2025', 'C:\Other\Studio') { Remove-Item -Recurse -Force $folder -ErrorAction Ignore }
Remove-Item -Recurse -Force 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\FL Studio 2025' -ErrorAction Ignore
$installer = "Jousimies-$Version-Windows-Installer.exe"
$p = Start-Process $installer -PassThru
$w = Await 'Setup - Jousimies'
Press $w '{ENTER}'; Shot 'parts' $w
Press $w '{ENTER}'; Shot 'ready' $w
Stop-Process -Id $p.Id -Force -ErrorAction Ignore
