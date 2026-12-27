# Puts a downloaded update in place after the game has closed, then starts the game again. Checks every file against version.json first.
param([int]$GamePid = 0, [switch]$NoStart)
$ErrorActionPreference = 'Stop'; $root = $PSScriptRoot; $u = Join-Path $root 'Update'; $log = Join-Path $root 'Update.log'
function Say($t) { "$(Get-Date -Format s) $t" | Out-File $log -Append -Encoding utf8 }
try {
  if ($GamePid) { try { Wait-Process -Id $GamePid -Timeout 60 } catch { } }
  Get-Process Denmark -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($root + '\') } | Wait-Process -Timeout 30
  $new = Get-Content (Join-Path $u 'version.json') -Raw -Encoding utf8 | ConvertFrom-Json; $stage = Join-Path $u 'new'; New-Item -ItemType Directory -Force $stage | Out-Null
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
  robocopy $stage $root /E /MOVE /R:20 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null; if ($LASTEXITCODE -ge 8) { throw "copying failed ($LASTEXITCODE)" }
  Copy-Item (Join-Path $u 'version.json') (Join-Path $root 'version.json') -Force; Say "now version $($new.version)"
} catch {
  Say "FAILED: $_"; if (-not $NoStart) { Add-Type -AssemblyName System.Windows.Forms; [void][System.Windows.Forms.MessageBox]::Show("Opdateringen mislykkedes, så spillet er ikke ændret færdigt.`n`n$_", 'Denmark') }
}
Remove-Item $u -Recurse -Force -ErrorAction SilentlyContinue
if (-not $NoStart) { Start-Process (Join-Path $root 'Denmark.exe') -ArgumentList '-fullscreen' }
