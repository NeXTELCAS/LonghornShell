# Check local media recognition without changing the desktop or importing settings.
param([Parameter(Mandatory=$true)][string]$Shell)
$ErrorActionPreference='Stop'
$Shell=(Resolve-Path $Shell).Path
$sample=Join-Path (Split-Path $Shell) 'Theme-Jade-v0.1.1.zip'
$work=Join-Path $env:TEMP ('Jade '+[guid]::NewGuid().ToString('N'))
$key='HKCU:\Software\NeXTELCAS\LonghornShell'
function Read-Pack {
    (Get-ItemProperty $key -Name ResourceFolder -ErrorAction SilentlyContinue).ResourceFolder
}
function Test-Media([string]$path,[int]$expected) {
    $p=Start-Process $Shell -ArgumentList ('"/checkresources='+$path+'"') -PassThru
    if(!$p.WaitForExit(30000)){ $p.Kill(); throw 'Media scan timeout' }
    if($p.ExitCode -ne 16+$expected){ throw "Scan returned $($p.ExitCode), expected $(16+$expected)" }
}
$before=Read-Pack
try {
    Test-Media '@jade' 15
    Test-Media $sample 15
    New-Item -ItemType Directory -Path $work -Force | Out-Null
    $bad=Join-Path $work 'bad.zip'
    Set-Content $bad 'invalid archive'
    Test-Media $bad 0
    $corrupt=[IO.File]::ReadAllBytes($sample)
    $corrupt[[int]($corrupt.Length/2)]=$corrupt[[int]($corrupt.Length/2)] -bxor 32
    [IO.File]::WriteAllBytes($bad,$corrupt)
    Test-Media $bad 0
    Expand-Archive -LiteralPath $sample -DestinationPath $work
    $pack=Join-Path $work 'Jade'
    Test-Media $pack 15
    Test-Media "$pack\wallpapers" 1
    Test-Media "$pack\missing" 0
    Set-Content "$pack\wallpapers\Tide.png" 'not an image'
    Test-Media $pack 14
    Remove-Item "$pack\sidebar" -Recurse
    Test-Media $pack 12
    Rename-Item "$pack\icons\start.ico" 'unknown.ico'
    Test-Media $pack 8
    Set-Content "$pack\sounds\menu.wav" 'not a wave'
    Test-Media $pack 0
    if((Read-Pack) -ne $before){ throw 'ResourceFolder changed during read-only scan' }
    Write-Host 'PASS embedded Jade, ZIP, corrupt archive, sample pack, loose wallpaper, missing path, corrupt media, slot names and read-only scan'
} finally {
    if(Test-Path $work){ Remove-Item -LiteralPath $work -Force -Recurse }
}
