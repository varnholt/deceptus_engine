param([string]$key = "right", [int]$holdMs = 1500)

# holds one key down for a while: SendKeys only taps a key, which an action game ignores.
# the scan code is looked up because SDL reads the scan code from the key message.
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class Keyboard {
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, IntPtr extra);
  [DllImport("user32.dll")] public static extern uint MapVirtualKey(uint code, uint mapType);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
  public const uint KEYUP = 0x0002;
}
"@

$keys = @{
  "left" = 0x25
  "up" = 0x26
  "right" = 0x27
  "down" = 0x28
  "space" = 0x20
  "ctrl" = 0x11
  "alt" = 0x12
}

$vk = $keys[$key]
if (-not $vk) { Write-Output "unknown key $key"; exit 1 }

$proc = Get-Process deceptus -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 } | Select-Object -First 1
if (-not $proc) { Write-Output "no deceptus window"; exit 1 }
[Keyboard]::SetForegroundWindow($proc.MainWindowHandle) | Out-Null
Start-Sleep -Milliseconds 400

$scan = [byte][Keyboard]::MapVirtualKey([uint32]$vk, 0)
[Keyboard]::keybd_event([byte]$vk, $scan, 0, [IntPtr]::Zero)
Start-Sleep -Milliseconds $holdMs
[Keyboard]::keybd_event([byte]$vk, $scan, [Keyboard]::KEYUP, [IntPtr]::Zero)

Write-Output "held $key (vk=$vk scan=$scan) for $holdMs ms, window=$($proc.MainWindowHandle)"
