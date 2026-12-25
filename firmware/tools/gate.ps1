# The verification gate of AGENTS.md, run side by side: the same commands, one PlatformIO workspace per lane.
# powershell -ExecutionPolicy Bypass -File firmware/tools/gate.ps1 [-Repo <checkout>] [-Id <name>] [-NativeOnly] [-Suites a,b]
# Give each checkout that is worked on at the same time its own -Id. Exit code: the number of failed lanes, 0 = green.
param([string]$Repo = '', [string]$Id = 'gate', [switch]$NativeOnly, [string]$Suites = '')
if (-not $Repo) { $Repo = (Resolve-Path "$PSScriptRoot\..\..").Path }
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"
$logs = Join-Path $env:TEMP "pebblit-gate-$Id"; New-Item -ItemType Directory -Force $logs | Out-Null
$all = Get-ChildItem "$Repo\firmware\test" -Directory | ForEach-Object Name
if ($Suites) {
  $unknown = $Suites -split ',' | Where-Object { $_ -notin $all }
  if ($unknown) { "GATE FAILED: no suite $($unknown -join ', ') in firmware/test"; exit 1 }  # else nothing runs, and that is green
  $all = $Suites -split ','
}
$lanes = @()
$n = [Math]::Min(2, @($all).Count)
for ($i = 0; $i -lt $n; $i++) {
  $mine = @(); for ($k = $i; $k -lt @($all).Count; $k += $n) { $mine += @($all)[$k] }
  $f = ($mine | ForEach-Object { "-f $_" }) -join ' '
  $lanes += @{ name = "native$i"; cmd = "`"$pio`" test -d firmware -e native $f" }
}
if (-not $NativeOnly) {
  $lanes += @{ name = 'build'; cmd = "`"$pio`" run -d firmware -e ttgo -j 3" }
  $lanes += @{ name = 'check'; cmd = "`"$pio`" check -d firmware -e ttgo --fail-on-defect=medium --fail-on-defect=high" }
  $lanes += @{ name = 'portaljs'; cmd = '(node firmware/tools/portal_js_test.mjs && node firmware/tools/portal_page_test.mjs)' }
}
# one gate at a time on this PC (4 cores, little free memory)
$lock = New-Object Threading.Mutex($false, 'Global\pebblit-gate')
try { $null = $lock.WaitOne() } catch [Threading.AbandonedMutexException] {}
$sw = [Diagnostics.Stopwatch]::StartNew()
foreach ($l in $lanes) {
  $l.log = Join-Path $logs "$($l.name).log"
  $bat = Join-Path $logs "$($l.name).cmd"
  # `||` and not a line of its own: when cmd cannot open the log it skips the command and leaves ERRORLEVEL at 0
  Set-Content -Encoding oem $bat "@echo off`r`nset PLATFORMIO_WORKSPACE_DIR=%USERPROFILE%\.pio-ws\pbv-$Id-$($l.name)`r`ncd /d `"$Repo`"`r`n$($l.cmd) > `"$($l.log)`" 2>&1 || exit /b 1"
  $l.p = Start-Process cmd.exe -ArgumentList '/c', "`"$bat`"" -PassThru -WindowStyle Hidden
  $null = $l.p.Handle  # keeps ExitCode readable
  Start-Sleep -Milliseconds 1500  # two that start at once can fail on PlatformIO's platforms.lock ("Permission denied")
}
$bad = 0
foreach ($l in $lanes) {
  $l.p.WaitForExit()
  $t = Get-Content $l.log
  if ($l.p.ExitCode -ne 0) {
    $bad++; "FAIL $($l.name) (exit $($l.p.ExitCode)) log: $($l.log)"
    $hits = $t | Select-String -Pattern 'FAILED|ERRORED|Errno|error:|Error |warning:|defect|undefined reference|:\s*FAIL' | Select-Object -First 25 | ForEach-Object Line
    if ($hits) { $hits } else { $t | Select-Object -Last 15 }
  } else {
    $s = $t | Select-String -Pattern 'test cases:|Flash:|RAM:|No defects|passed, ' | ForEach-Object { $_.Line.Trim() }
    "ok   $($l.name): $($s -join ' | ')"
    $w = @($t | Select-String -Pattern 'warning:' | Where-Object { $_.Line -match 'pet_core|pet_games|firmware.src|src[\\/]' })
    if ($w.Count) { "     $($w.Count) compiler warnings:"; $w | Select-Object -First 8 | ForEach-Object Line }
  }
}
"GATE $(if ($bad) { "FAILED ($bad lanes)" } else { 'GREEN' }) in $([int]$sw.Elapsed.TotalSeconds) s"
$lock.ReleaseMutex()
exit $bad
