param([string]$keys = "{RIGHT}", [int]$holdMs = 1500)

Add-Type -AssemblyName System.Windows.Forms
$shell = New-Object -ComObject WScript.Shell
$proc = Get-Process deceptus -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $proc) { Write-Output "no deceptus process"; exit 1 }
[void]$shell.AppActivate($proc.Id)
Start-Sleep -Milliseconds 500
[System.Windows.Forms.SendKeys]::SendWait($keys)
Start-Sleep -Milliseconds $holdMs
Write-Output "sent $keys"
