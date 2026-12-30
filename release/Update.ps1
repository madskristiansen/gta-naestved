# Puts a downloaded update in place after the game has closed, then starts the game again. Checks every file against version.json first.
param([int]$GamePid = 0, [switch]$NoStart)
$ErrorActionPreference = 'Stop'; $root = $PSScriptRoot; $u = Join-Path $root 'Update'; $log = Join-Path $root 'Update.log'; $going = Join-Path $u 'going.txt'
$one = New-Object Threading.Mutex -ArgumentList $false, ('DenmarkUpdate' + $root.ToLower().GetHashCode()); try { if (-not $one.WaitOne(0)) { exit } } catch [Threading.AbandonedMutexException] { }   # one at a time
function Say($t) { "$(Get-Date -Format s) $t" | Out-File $log -Append -Encoding utf8 }
try {
  if ($GamePid) { try { Wait-Process -Id $GamePid -Timeout 60 } catch { } }
  Get-Process Denmark -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($root + '\') } | Wait-Process -Timeout 30
  $new = Get-Content (Join-Path $u 'version.json') -Raw -Encoding utf8 | ConvertFrom-Json; $stage = Join-Path $u 'new'; New-Item -ItemType Directory -Force $stage | Out-Null
  if (-not (Test-Path $going)) {   # otherwise it was stopped while the files were being put in place: all are checked, so go on from there
  foreach ($p in $new.parts) {
    $z = Join-Path $u $p.name; if (-not (Test-Path $z)) { continue }
    $f = [IO.File]::OpenRead($z); try { $h = [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash($f)).Replace('-', '') } finally { $f.Close() }   # not Get-FileHash: missing when started from PowerShell 7
    if ($h -ne $p.sha256) { throw "wrong checksum: $($p.name)" }
    & "$env:SystemRoot\System32\tar.exe" -xf $z -C $stage; if ($LASTEXITCODE) { throw "cannot unpack $($p.name)" }; Say "unpacked $($p.name)"
  }
  $done = Join-Path $u 'patched.txt'   # parts the game has already built from the old files and a small patch: check every file
  if (Test-Path $done) { foreach ($l in Get-Content $done -Encoding utf8) { $n, $from = $l.Split('|'); $q = $new.patches | Where-Object { $_.name -eq $n -and $_.from -eq $from }
    if (-not $q) { throw "unknown patch: $l" }
    foreach ($x in $q.files) { $f = [IO.File]::OpenRead((Join-Path $stage $x.p)); try { $h = [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash($f)).Replace('-', '') } finally { $f.Close() }; if ($h -ne $x.sha256) { throw "wrong checksum: $($x.p)" } }
    Say "patched $n, $(@($q.files).Count) files" } }
  Set-Content $going 'checked' -Encoding ascii }
  # Moved, not copied: it takes no time, so the game is never left with some files of each version. What cannot be moved is tried again.
  $c = (Resolve-Path $stage).Path.Length + 1
  foreach ($f in Get-ChildItem $stage -Recurse -File -Force) {
    $to = Join-Path $root $f.FullName.Substring($c); New-Item -ItemType Directory -Force (Split-Path $to) | Out-Null
    for ($i = 0; ; $i++) { try { if (Test-Path -LiteralPath $to) { [IO.File]::Replace($f.FullName, $to, [NullString]::Value) } else { [IO.File]::Move($f.FullName, $to) }; break } catch { if ($i -ge 30) { throw }; Start-Sleep 1 } }
  }
  Copy-Item (Join-Path $u 'version.json') (Join-Path $root 'version.json') -Force; Say "now version $($new.version)"
} catch {
  $bad = $true; Say "FAILED: $_"; if (-not $NoStart) { Add-Type -AssemblyName System.Windows.Forms; [void][System.Windows.Forms.MessageBox]::Show("Opdateringen mislykkedes, så spillet er ikke ændret færdigt.`n`n$_", 'Denmark') }
}
if (-not ($bad -and (Test-Path $going))) { Remove-Item $u -Recurse -Force -ErrorAction SilentlyContinue }   # half in place: kept, and gone on with at the next start
$one.ReleaseMutex(); if ($bad -and (Test-Path $going)) { exit 1 }
if (-not $NoStart) { Start-Process (Join-Path $root 'Denmark.exe') -ArgumentList '-fullscreen' }
