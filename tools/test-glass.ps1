# Run on a Windows test account with Clear Jade. Use -Extended after enabling both glass options.
# Exercises actual Explorer rendering. /exshots writes premultiplied top-down DIBs.
param([Parameter(Mandatory)][string]$Shell, [double[]]$Scales = @(1,1.25,1.5,2), [switch]$Extended, [switch]$OpaqueSettings)
$ErrorActionPreference = 'Stop'
$root = Join-Path $env:TEMP ("Jade-" + [guid]::NewGuid().ToString("N"))
function Get-Alpha([byte[]]$Image, [int]$X, [int]$Y) {
    $offset = [BitConverter]::ToInt32($Image,10)
    $width = [BitConverter]::ToInt32($Image,18)
    $height = [BitConverter]::ToInt32($Image,22)
    if ($height -gt 0) { $Y = $height - $Y - 1 }
    return $Image[$offset + 4 * ($Y * $width + $X) + 3]
}
$expected = if ($Extended) { "226,207,172,207" } else { "255,255,255,255" }
$settingsExpected = if ($OpaqueSettings) { "255,255" } else { "186,214" }
foreach ($s in $Scales) {
    $scale = $s.ToString([cultureinfo]::InvariantCulture)
    $dir = Join-Path $root $scale
    New-Item -ItemType Directory -Path $dir -Force | Out-Null
    $p = Start-Process $Shell -ArgumentList ('"/exshots={0}" /scale={1}' -f $dir,$scale) -PassThru
    if (!$p.WaitForExit(120000)) { $p.Kill(); throw "timed out at $scale" }
    if ($p.ExitCode -ne 0) { throw "Exit code $($p.ExitCode) at $scale" }
    Get-Content "$env:LOCALAPPDATA\LonghornShellPortable\LonghornShell.log" | Where-Object { $_ -match 'list ready' } | Select-Object -Last 3 | ForEach-Object { Write-Host $_ }
    $bmp = [IO.File]::ReadAllBytes("$dir\ex-01-computer.bmp")
    $max = [IO.File]::ReadAllBytes("$dir\ex-08-max.bmp")
    $settings = [IO.File]::ReadAllBytes("$dir\ex-10-settings.bmp")
    $cp = [IO.File]::ReadAllBytes("$dir\ex-06-controlpanel.bmp")
    $width = [BitConverter]::ToInt32($bmp,18)
    $head = Get-Alpha $bmp (450*$s) (25*$s)
    $body = Get-Alpha $bmp (830*$s) (615*$s)
    $nav = Get-Alpha $bmp (120*$s) (600*$s)
    $dark = Get-Alpha $max (450*$s) (25*$s)
    $side = Get-Alpha $settings (10*$s) (550*$s)
    $paper = Get-Alpha $settings (830*$s) (590*$s)
    $filter = Get-Alpha $cp (123*$s) (440*$s)
    $n = @(Get-ChildItem "$dir\*.bmp").Count
    $sheets = @(Get-ChildItem "$dir\prop-*.bmp").Count
    $status = "x$scale  w=$width  bmp=$n  tabs=$sheets  alpha=$head,$body,$nav,$dark,$side,$paper,$filter"
    Write-Host $status
    if ($width -ne 900*$s -or $sheets -ne 17 -or $n -lt 32 -or $head -lt 60 -or $head -gt 200 -or
        "$body,$nav,$dark,$filter" -ne $expected -or "$side,$paper" -ne $settingsExpected) {
        throw "Check $dir"
    }
    Remove-Item -LiteralPath $dir -Recurse -Force
}
Remove-Item -LiteralPath $root
Write-Host "PASS $Shell"
