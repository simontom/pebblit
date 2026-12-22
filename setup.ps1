<#
.SYNOPSIS
  Checks (default) or installs everything needed to develop Pebblit on Windows.
.EXAMPLE
  powershell -ExecutionPolicy Bypass -File setup.ps1                   # check only, changes nothing
  powershell -ExecutionPolicy Bypass -File setup.ps1 -Install          # install missing required tools
  powershell -ExecutionPolicy Bypass -File setup.ps1 -Install -Extras  # also GitHub CLI, Trail, Claude skills
.NOTES
  -Extras adds Trail's hooks and two skill plugins to ~/.claude, which affects every repo on the machine.
  Exit code: 0 = all required tools present, 1 = something required is missing.
#>
param([switch]$Install, [switch]$Extras)

$ErrorActionPreference = 'Continue'
$PioVersion = '6.2.0'
$TrailVersion = '0.30.5'
$Penv = Join-Path $env:USERPROFILE '.platformio\penv'
$Pio = Join-Path $Penv 'Scripts\pio.exe'
$Firmware = Join-Path $PSScriptRoot 'firmware'

function Update-SessionPath {
  # Installers change the registry PATH, not the one this process started with.
  # Keep entries unique: cmd.exe stops finding programs when PATH passes 8191 characters.
  $all = @([Environment]::GetEnvironmentVariable('Path', 'Machine'),
    [Environment]::GetEnvironmentVariable('Path', 'User'), $env:Path) -join ';'
  $env:Path = (($all -split ';' | Where-Object { $_ } | Select-Object -Unique) -join ';')
}

function Get-ToolVersion([string]$Exe) {
  # Runs the tool: the Microsoft Store "python" alias exists on PATH but is not Python.
  if (-not (Get-Command $Exe -ErrorAction SilentlyContinue)) { return $null }
  # Read all output first: "| Select-Object -First 1" kills the tool early and spoils $LASTEXITCODE.
  $out = @(& $Exe --version 2>$null)
  if ($LASTEXITCODE -eq 0 -and $out) { return "$($out[0])" }
  return $null
}

function Install-WingetPackage([string]$Id, [string]$Override) {
  # --no-upgrade: never touch a package that is already installed.
  $wingetArgs = @('install', '--id', $Id, '-e', '--source', 'winget', '--no-upgrade',
    '--accept-package-agreements', '--accept-source-agreements')
  if ($Override) { $wingetArgs += @('--override', $Override) }
  & winget @wingetArgs | Out-Host
}

function Get-Python3 {
  $v = Get-ToolVersion 'python'
  if ($v -match '^Python 3\.(\d+)' -and [int]$Matches[1] -ge 9) { return $v }
  return $null
}

function Install-PlatformIO {
  & python -m venv $Penv | Out-Host
  & (Join-Path $Penv 'Scripts\python.exe') -m pip install "platformio==$PioVersion" | Out-Host
}

function Get-EspPlatform {
  $want = $null
  if ((Get-Content (Join-Path $Firmware 'platformio.ini') -Raw) -match 'espressif32@([\d.]+)') { $want = $Matches[1] }
  $platforms = Join-Path $env:USERPROFILE '.platformio\platforms'
  foreach ($f in Get-ChildItem (Join-Path $platforms 'espressif32*\platform.json') -ErrorAction SilentlyContinue) {
    $have = (Get-Content $f.FullName -Raw | ConvertFrom-Json).version
    if ($have -eq $want) { return "espressif32 $have" }
  }
  return $null
}

function Get-Trail {
  $v = Get-ToolVersion 'trail'
  if ($v -and (Test-Path (Join-Path $env:USERPROFILE '.claude\skills\trail\SKILL.md'))) { return $v }
  return $null
}

function Install-Trail {
  & npm.cmd install -g "@trailhq/trail-code@$TrailVersion" | Out-Host
  Update-SessionPath
  # init also writes files into its target repo. Point it at an empty folder, so only ~/.claude is wired.
  $tmp = Join-Path $env:TEMP ("pebblit-trail-" + [guid]::NewGuid().ToString('N'))
  New-Item -ItemType Directory $tmp | Out-Null
  & trail.cmd init $tmp --no-build --no-agents -y --plain | Out-Host
}

function Get-ClaudePlugin([string]$Name) {
  $file = Join-Path $env:USERPROFILE '.claude\plugins\installed_plugins.json'
  if (-not (Test-Path $file)) { return $null }
  $entry = (Get-Content $file -Raw | ConvertFrom-Json).plugins."$Name@claude-plugins-official"
  if ($entry) { return "$(@($entry)[0].version)" }
  return $null
}

function Install-ClaudePlugin([string]$Name) {
  & claude plugin marketplace add anthropics/claude-plugins-official | Out-Host
  & claude plugin install "$Name@claude-plugins-official" --scope user | Out-Host
}

$items = @(
  @{ Name = 'Git'; Test = { Get-ToolVersion 'git' }; Fix = { Install-WingetPackage 'Git.Git' } }
  @{ Name = 'Node.js (portal tests)'; Test = { Get-ToolVersion 'node' }; Fix = { Install-WingetPackage 'OpenJS.NodeJS.LTS' } }
  @{ Name = 'Python 3.9+ (tools, PlatformIO)'; Test = { Get-Python3 }
    Fix = { Install-WingetPackage 'Python.Python.3.14' '/quiet InstallAllUsers=0 PrependPath=1' } }
  @{ Name = 'Host g++ (native tests)'; Test = { Get-ToolVersion 'g++' }; Fix = { Install-WingetPackage 'BrechtSanders.WinLibs.POSIX.UCRT' } }
  @{ Name = 'PlatformIO'; Test = { Get-ToolVersion $Pio }; Fix = { Install-PlatformIO } }
  @{ Name = 'ESP32 platform + libraries'; Test = { Get-EspPlatform }; Fix = { & $Pio pkg install -d $Firmware | Out-Host } }
  @{ Name = 'GitHub CLI'; Extra = $true; Test = { Get-ToolVersion 'gh' }; Fix = { Install-WingetPackage 'GitHub.cli' } }
  @{ Name = 'Claude Code CLI (installs plugins)'; Extra = $true; Test = { Get-ToolVersion 'claude' }
    Fix = { Install-WingetPackage 'Anthropic.ClaudeCode' } }
  @{ Name = 'Matt Pocock skills'; Extra = $true; Test = { Get-ClaudePlugin 'mattpocock-skills' }
    Fix = { Install-ClaudePlugin 'mattpocock-skills' } }
  @{ Name = 'Superpowers skills'; Extra = $true; Test = { Get-ClaudePlugin 'superpowers' }
    Fix = { Install-ClaudePlugin 'superpowers' } }
  @{ Name = 'Trail (code map, session learnings)'; Extra = $true; Test = { Get-Trail }; Fix = { Install-Trail } }
  @{ Name = 'Trail code map of this repo'; Extra = $true  # Trail keeps it in graft/ (git-ignored)
    Test = { if (Test-Path (Join-Path $PSScriptRoot 'graft\INDEX.md')) { 'built' } }
    Fix = { & trail.cmd build $PSScriptRoot | Out-Host } }
)

$missing = 0
foreach ($i in $items) {
  $found = & $i.Test
  if (-not $found -and $Install -and (-not $i.Extra -or $Extras)) {
    Write-Host "[INSTALL] $($i.Name)"
    & $i.Fix
    Update-SessionPath
    $found = & $i.Test
  }
  if ($found) { Write-Host "[OK]       $($i.Name): $found" }
  elseif ($i.Extra) { Write-Host "[OPTIONAL] $($i.Name): missing (-Install -Extras)" }
  else { Write-Host "[MISSING]  $($i.Name)"; $missing++ }
}

$board = Get-CimInstance Win32_PnPEntity -Filter "DeviceID LIKE 'USB\\VID_10C4&PID_EA60%'" | Select-Object -First 1
if (-not $board) {
  Write-Host '[INFO]     Board: not found. Plug it in; if no COM port appears, install the Silicon Labs CP210x VCP driver.'
} elseif ($board.Name -match '\((COM\d+)\)') {
  Write-Host "[OK]       Board: $($Matches[1])"
  if ($Matches[1] -ne 'COM4') { Write-Host '[INFO]     firmware/tools/drive.py and the docs assume COM4: change the port there or in Device Manager.' }
} else { Write-Host '[INFO]     Board: connected, but it has no COM port. Install the Silicon Labs CP210x VCP driver.' }

if ($missing) { Write-Host "`n$missing required item(s) missing. After an install, open a new terminal and run this again."; exit 1 }
Write-Host "`nAll required tools are present."
exit 0
