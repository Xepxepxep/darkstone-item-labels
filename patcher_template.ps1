# Darkstone (1999) - ground item labels. Patches a Darkstone.exe based on version 1.0.5B.
# Contains no game code: only the mod itself and hashes used to check that the exe is supported.
# Usage: drop Darkstone.exe onto DarkstoneLabels.bat, or put the files into the game folder and run the .bat.
param([string]$Exe, [switch]$Uninstall, [double]$TextSize = 1.0)
$ErrorActionPreference = 'Stop'

$Blob = @BLOB@
$SizeAt = @SIZEOFS@; $RawLen = @RAWLEN@; $VSize = @VSIZE@; $LinkBase = @BASE@
$AbsFix = @(@ABS@)      # dwords that move together with the section
$RelFix = @(@REL@)      # calls from the section back into the game
$Funcs = @{              # game functions the mod calls: address = SHA-256 (first 8 bytes) of 32 bytes
@FUNCS@
}
$Sites = @(              # the three places redirected to the mod
@SITES@
)

function Stop-Patch([string]$Text) { throw [System.ApplicationException]$Text }
function Get-U16($o) { [int][BitConverter]::ToUInt16($script:d, $o) }
function Get-U32($o) { [long][BitConverter]::ToUInt32($script:d, $o) }
function Set-U32([byte[]]$b, $o, [long]$v) { [BitConverter]::GetBytes([uint32]($v -band 0xFFFFFFFFL)).CopyTo($b, $o) }
function Get-Aligned([long]$x, [long]$a) { [long]([math]::Floor(($x + $a - 1) / $a) * $a) }
function Get-Hex([byte[]]$b, $o, $n) { ([BitConverter]::ToString($b, $o, $n) -replace '-', '').ToLower() }

try {
  if (-not $Exe) { $Exe = Join-Path $PSScriptRoot 'Darkstone.exe' }
  if (-not (Test-Path -LiteralPath $Exe -PathType Leaf)) { Stop-Patch "File not found: $Exe`nDrop your Darkstone.exe onto DarkstoneLabels.bat." }
  $Exe = (Resolve-Path -LiteralPath $Exe).ProviderPath
  $bak = Join-Path (Split-Path $Exe) ([IO.Path]::GetFileNameWithoutExtension($Exe) + '_before_labels.exe')
  $d = [IO.File]::ReadAllBytes($Exe)
  if ($d.Length -lt 4096 -or (Get-U16 0) -ne 0x5A4D) { Stop-Patch 'This is not a Windows program.' }
  $pe = [int](Get-U32 60)
  if ($pe -gt $d.Length - 1024 -or (Get-U32 $pe) -ne 0x4550 -or (Get-U16 ($pe + 24)) -ne 0x10B) { Stop-Patch 'This is not a 32-bit Windows program.' }
  $n = Get-U16 ($pe + 6); $opt = $pe + 24; $so = $opt + (Get-U16 ($pe + 20))
  $sec = @(for ($i = 0; $i -lt $n; $i++) { $h = $so + 40 * $i
    [pscustomobject]@{ Name = [Text.Encoding]::ASCII.GetString($d, $h, 8).Trim([char]0); VS = Get-U32 ($h + 8); VA = Get-U32 ($h + 12); RS = Get-U32 ($h + 16); Raw = Get-U32 ($h + 20) } })
  $have = $sec.Name -contains '.labels'

  if ($Uninstall) {
    if (-not $have) { Stop-Patch 'The mod is not installed in this file.' }
    if (-not (Test-Path -LiteralPath $bak)) { Stop-Patch "Backup not found: $bak" }
    Copy-Item -LiteralPath $bak -Destination $Exe -Force; Remove-Item -LiteralPath $bak
    Write-Host 'Mod removed, the previous exe is back.' -ForegroundColor Green; exit 0
  }
  if ($have) { Stop-Patch 'The mod is already installed in this file. To update it or change the text size, run Uninstall.bat first.' }
  if (-not ($TextSize -ge 0.3 -and $TextSize -le 3)) { Stop-Patch 'TEXTSIZE must be between 0.3 and 3.' }
  if ($sec.Name -contains '.bind') { Stop-Patch "This is the original Steam exe. It is encrypted, so it cannot be patched.`nNothing was changed." }

  # file offset of an address, through the section table
  function Get-Offset([long]$va) { $r = $va - 0x400000
    foreach ($s in $sec) { if ($r -ge $s.VA -and $r + 32 -le $s.VA + $s.RS -and $r - $s.VA + $s.Raw + 32 -le $d.Length) { return [int]($r - $s.VA + $s.Raw) } }; return -1 }
  $bad = 'This exe is not based on Darkstone 1.0.5B, or another mod changed the same code.'
  if ((Get-U32 ($opt + 28)) -ne 0x400000) { Stop-Patch "$bad`nNothing was changed." }
  $sha = [Security.Cryptography.SHA256]::Create()
  foreach ($k in $Funcs.Keys) { $o = Get-Offset ([Convert]::ToInt64($k, 16))
    if ($o -lt 0 -or (Get-Hex $sha.ComputeHash($d, $o, 32) 0 8) -ne $Funcs[$k]) { Stop-Patch "$bad (function $k)`nNothing was changed." } }
  foreach ($s in $Sites) { $o = Get-Offset $s.va
    if ($o -lt 0 -or (Get-Hex $d $o ($s.old.Length / 2)) -ne $s.old) { Stop-Patch ("$bad (call {0:x})`nNothing was changed." -f $s.va) } }

  # new section after the last one, wherever that is
  $fa = Get-U32 ($opt + 36); $sa = Get-U32 ($opt + 32); $rva = 0L; $firstRaw = [long]$d.Length
  foreach ($s in $sec) { $e = Get-Aligned ($s.VA + [math]::Max($s.VS, $s.RS)) $sa; if ($e -gt $rva) { $rva = $e }; if ($s.RS -and $s.Raw -lt $firstRaw) { $firstRaw = $s.Raw } }
  $h = $so + 40 * $n
  if ($h + 40 -gt $firstRaw -or $h + 40 -gt (Get-U32 ($opt + 60))) { Stop-Patch "No room for one more section in this exe.`nNothing was changed." }
  for ($i = $h; $i -lt $h + 40; $i++) { if ($d[$i]) { Stop-Patch "No room for one more section in this exe.`nNothing was changed." } }
  $va = 0x400000 + $rva; $delta = $va - $LinkBase
  $code = New-Object byte[] $RawLen; [Convert]::FromBase64String($Blob).CopyTo($code, 0)
  foreach ($o in $AbsFix) { Set-U32 $code $o ([long][BitConverter]::ToUInt32($code, $o) + $delta) }
  foreach ($o in $RelFix) { Set-U32 $code $o ([long][BitConverter]::ToUInt32($code, $o) - $delta) }
  $raw = Get-Aligned $d.Length $fa; $rs = Get-Aligned $RawLen $fa
  $new = New-Object byte[] ($raw + $rs); $d.CopyTo($new, 0); $code.CopyTo($new, $raw)
  [BitConverter]::GetBytes([float]$TextSize).CopyTo($new, $raw + $SizeAt)
  foreach ($s in $Sites) { $o = Get-Offset $s.va; $len = $s.old.Length / 2
    $new[$o] = 0xE8; Set-U32 $new ($o + 1) ($va + $s.to - $s.va - 5); for ($i = 5; $i -lt $len; $i++) { $new[$o + $i] = 0x90 } }
  [Text.Encoding]::ASCII.GetBytes('.labels').CopyTo($new, $h)
  Set-U32 $new ($h + 8) $VSize; Set-U32 $new ($h + 12) $rva; Set-U32 $new ($h + 16) $rs; Set-U32 $new ($h + 20) $raw; Set-U32 $new ($h + 36) 0xE0000060L
  [BitConverter]::GetBytes([uint16]($n + 1)).CopyTo($new, $pe + 6)
  Set-U32 $new ($opt + 56) (Get-Aligned ($rva + $VSize) $sa)

  Copy-Item -LiteralPath $Exe -Destination $bak -Force
  [IO.File]::WriteAllBytes($Exe, $new)
  Write-Host "Done. Hold Alt in the game to see the names of items on the ground." -ForegroundColor Green
  Write-Host "Backup of your exe: $bak"
  exit 0
} catch {
  Write-Host $_.Exception.Message -ForegroundColor Red
  exit 1
}
