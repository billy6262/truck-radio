# Grab a screenshot of the RadioDisplay screen over the display's "UART" Type-C port.
#
#   powershell -ExecutionPolicy Bypass -File tools\ui_screenshot.ps1 -Port COM5 -Out shot.png
#   ... -Commands "DV"   # send debug keys first (D = demo state, V = volume gauge, T = set-time)
#
# Needs UI_DEBUG_COMMANDS 1 in RadioDisplay/config.h, the Arduino Serial Monitor closed,
# and Python with Pillow (for the PNG). See uiDebugPoll() in display_ui.cpp for the keys.
param(
  [string]$Port = "COM5",
  [string]$Out = "ui_shot.png",
  [string]$Commands = "",
  [int]$ShotBaud = 921600
)
$ErrorActionPreference = 'Stop'
$Out = [IO.Path]::GetFullPath($Out)

$sp = New-Object System.IO.Ports.SerialPort $Port, 115200, 'None', 8, 'One'
$sp.DtrEnable = $false   # keep the auto-reset circuit idle
$sp.RtsEnable = $false
$sp.ReadBufferSize = 4MB
$sp.Open()
try {
  foreach ($ch in $Commands.ToCharArray()) { $sp.Write([string]$ch); Start-Sleep -Milliseconds 700 }
  Start-Sleep -Milliseconds 400
  $sp.DiscardInBuffer()
  $sp.Write("S")
  $acc = ""; $w = 0; $h = 0
  $sw = [Diagnostics.Stopwatch]::StartNew()
  while ($sw.Elapsed.TotalSeconds -lt 6) {
    $acc += $sp.ReadExisting()
    if ($acc -match "@@SHOT (\d+) (\d+)\r?\n") { $w = [int]$Matches[1]; $h = [int]$Matches[2]; break }
    Start-Sleep -Milliseconds 5
  }
  if (-not $w) { throw "no screenshot header from $Port (UI_DEBUG_COMMANDS off, or Serial Monitor open?)" }
  $sp.BaudRate = $ShotBaud
  $n = $w * $h * 3
  $buf = New-Object byte[] $n
  $off = 0
  $sp.ReadTimeout = 4000
  while ($off -lt $n) { $off += $sp.BaseStream.Read($buf, $off, $n - $off) }
  $sp.BaudRate = 115200
} finally {
  $sp.Close()
}

$raw = [IO.Path]::ChangeExtension($Out, ".rgb")
[IO.File]::WriteAllBytes($raw, $buf)
python -c "import sys; from PIL import Image; Image.frombytes('RGB', (int(sys.argv[2]), int(sys.argv[3])), open(sys.argv[1], 'rb').read()).save(sys.argv[4])" $raw $w $h $Out
Remove-Item $raw
"saved $Out (${w}x${h})"
