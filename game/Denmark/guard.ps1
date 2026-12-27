# Runs beside a test; stops only this project's Unreal process if free memory gets critically low. Logs the lowest value seen.
param([string]$Out, [int]$MinMB = 700)
$low = 99999; $bad = 0; $seen = $false; $t0 = Get-Date; $w = 0
while ($true) {
  $f = [int]((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1024); if ($f -lt $low) { $low = $f }
  $p = Get-CimInstance Win32_Process -Filter "Name like 'UnrealEditor%'" | Where-Object { $_.CommandLine -like '*game2*Denmark.uproject*' }
  if ($p) { $seen = $true } elseif ($seen -or ((Get-Date) - $t0).TotalSeconds -gt 40) { break }
  $w = [math]::Max($w, @(Get-Process ShaderCompileWorker -EA SilentlyContinue).Count)
  if ($f -lt $MinMB) { $bad++ } else { $bad = 0 }
  if ($bad -ge 3) { $p | ForEach-Object { Stop-Process -Id $_.ProcessId -Force }; "STOPPED: free memory $f MB" | Out-File $Out -Append; break }
  Start-Sleep 2
}
"lowest free memory $low MB, most shader workers $w" | Out-File $Out -Append
