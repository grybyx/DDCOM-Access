@echo off
rem DDAccess: packs logs, settings and protocols into a ZIP file on the desktop.
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$d = Join-Path (Get-Location) 'DDAccess';" ^
  "if (-not (Test-Path (Join-Path $d 'DDAccess.log'))) { $d = Join-Path $env:LOCALAPPDATA 'DDAccess' };" ^
  "$ts = Get-Date -Format 'yyyy-MM-dd_HH-mm-ss';" ^
  "$desk = [Environment]::GetFolderPath('Desktop');" ^
  "$out = Join-Path $desk ('DDAccess_Daten_' + $ts + '.zip');" ^
  "$tmp = Join-Path $env:TEMP ('DDAccess_Daten_' + $ts);" ^
  "New-Item -ItemType Directory -Path $tmp -Force | Out-Null;" ^
  "Get-ChildItem -Path $d -File | Where-Object { $_.Extension -in '.log','.ini','.txt' } | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $tmp -ErrorAction SilentlyContinue };" ^
  "$p = Join-Path $d 'Protokolle'; if (Test-Path $p) { Copy-Item -LiteralPath $p -Destination $tmp -Recurse -ErrorAction SilentlyContinue };" ^
  "Compress-Archive -Path (Join-Path $tmp '*') -DestinationPath $out -Force;" ^
  "Remove-Item -LiteralPath $tmp -Recurse -Force;" ^
  "Write-Host ('Done / Fertig: ' + $out)"
pause
