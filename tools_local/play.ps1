param(
  [string]$keys = "right",
  [int]$holdMs = 1500,
  [string]$out = "capture.png",
  [switch]$captureDown
)

# Drives the game without a human: focus the window, hold one or more keys, then
# grab the window. All steps run in one process so the game keeps the focus while
# the keys are down (it pauses when the focus goes away).
#
# Usage: play.ps1 -keys right -holdMs 1500
#        play.ps1 -keys "right,space" -holdMs 900

Add-Type -AssemblyName System.Drawing

Add-Type @"
using System;
using System.Runtime.InteropServices;
public class PlayDpi {
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
}
"@
[PlayDpi]::SetProcessDPIAware() | Out-Null
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class Play {
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, IntPtr extra);
  [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint mapType);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hwnd, IntPtr pid);
  [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint from, uint to, bool attach);
  [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hwnd, int cmd);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hwnd, IntPtr hdc, uint flags);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hwnd, out RECT rect);
  public const uint KEYUP = 0x0002;
  public struct RECT { public int Left, Top, Right, Bottom; }
}
"@

$vks = @{
  left = 0x25; up = 0x26; right = 0x27; down = 0x28
  space = 0x20; ctrl = 0x11; alt = 0x12; return = 0x0D; escape = 0x1B; shift = 0x10; c = 0x43
  none = 0x00
}

$proc = Get-Process deceptus -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1
if (-not $proc) { Write-Output "no deceptus window"; exit 1 }
$hwnd = $proc.MainWindowHandle

# windows only lets the foreground process change focus, so attach to whatever
# holds it, switch, and detach again
$foregroundThread = [Play]::GetWindowThreadProcessId([Play]::GetForegroundWindow(), [IntPtr]::Zero)
$ownThread = [Play]::GetCurrentThreadId()
[Play]::AttachThreadInput($ownThread, $foregroundThread, $true) | Out-Null
[Play]::ShowWindow($hwnd, 9) | Out-Null
[Play]::SetForegroundWindow($hwnd) | Out-Null
Start-Sleep -Milliseconds 300
[Play]::AttachThreadInput($ownThread, $foregroundThread, $false) | Out-Null

$down = @()
foreach ($name in $keys.Split(",")) {
  $name = $name.Trim().ToLower()
  $vk = $vks[$name]
  if ($null -eq $vk) { Write-Output "unknown key $name"; continue }
  if ($vk -eq 0) { continue }
  $scan = [byte][Play]::MapVirtualKey([uint32]$vk, 0)
  [Play]::keybd_event([byte]$vk, $scan, 0, [IntPtr]::Zero)
  $down += ,@($vk, $scan)
}
Start-Sleep -Milliseconds $holdMs
if (-not $captureDown) {
  foreach ($k in $down) {
    [Play]::keybd_event([byte]$k[0], [byte]$k[1], [Play]::KEYUP, [IntPtr]::Zero)
  }
  Start-Sleep -Milliseconds 120
}

$rect = New-Object Play+RECT
[Play]::GetWindowRect($hwnd, [ref]$rect) | Out-Null
$width = $rect.Right - $rect.Left
$height = $rect.Bottom - $rect.Top
$bitmap = New-Object System.Drawing.Bitmap $width, $height
$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
$hdc = $graphics.GetHdc()
$ok = [Play]::PrintWindow($hwnd, $hdc, 2)
$graphics.ReleaseHdc($hdc)
$graphics.Dispose()
$bitmap.Save((Join-Path $PSScriptRoot $out), [System.Drawing.Imaging.ImageFormat]::Png)
$bitmap.Dispose()

if ($captureDown) {
  foreach ($k in $down) {
    [Play]::keybd_event([byte]$k[0], [byte]$k[1], [Play]::KEYUP, [IntPtr]::Zero)
  }
}

Write-Output "keys=$keys hold=$holdMs captured $width x $height ok=$ok"
