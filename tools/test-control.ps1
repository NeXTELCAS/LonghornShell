# Run in a clean English Windows test account. This changes LanguageZH temporarily.
param([Parameter(Mandatory)][string]$Shell,[switch]$DisposableVM)
if (!$DisposableVM) {throw 'Requires -DisposableVM'}
$ErrorActionPreference='Stop'
$Shell=(Resolve-Path $Shell).Path
$control=$Shell
$key='HKCU:\Software\NeXTELCAS\LonghornShell'
$old=(Get-ItemProperty $key -Name LanguageZH -ErrorAction SilentlyContinue).LanguageZH
if (!(Test-Path $key)) {New-Item $key | Out-Null}
if (!('ControlTest' -as [type])) {
Add-Type @'
using System;
using System.Runtime.InteropServices;
public class ControlTest {
    public static IntPtr Find(string cls) {return FindWindow(cls,null);}
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string cls,string title);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h,int id);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h,int m,IntPtr w,IntPtr l);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,int m,IntPtr w,IntPtr l);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h,out Rect r);
    [StructLayout(LayoutKind.Sequential)] struct Rect {public int x,y,w,h;}
    public static bool Size(IntPtr h,double scale) {
        Rect r; return GetClientRect(h,out r) && r.w==720*scale && r.h==540*scale;
    }
}
'@
}
function Await-Control($label,[scriptblock]$test) {
    for($i=0;$i -lt 160;$i++) {
        if (& $test) {return}
        Start-Sleep -Milliseconds 75
    }
    throw "Timeout: $label"
}
function Click-Control($id) {
    $b=[ControlTest]::GetDlgItem($panel,$id)
    if (![ControlTest]::IsWindowVisible($b) -or ![ControlTest]::PostMessage($b,245,0,0)) {throw "Missing control $id"}
    Start-Sleep -Milliseconds 220
}
if ([ControlTest]::Find('LonghornControlWnd') -ne [IntPtr]::Zero -or
    [ControlTest]::Find('LonghornExplorer') -ne [IntPtr]::Zero) {throw 'Close Longhorn first'}
$saved=@{}
foreach($name in 'KeepPins','TaskGrouping','AutoUpdate','RecommendLonghorn','StartSearch','AllProgramsList','TaskbarSearch','TaskbarDesktops','TrayOnTaskbar','ClockOnTaskbar','NotificationCenter','GlassPanes','GlassMaximized') {
    $saved[$name]=(Get-ItemProperty $key -Name $name -ErrorAction SilentlyContinue).$name
}
try {
    New-ItemProperty $key RecommendLonghorn -PropertyType DWord -Value 0 -Force | Out-Null
    New-ItemProperty $key AutoUpdate -PropertyType DWord -Value 0 -Force | Out-Null
    foreach($scale in 1,1.25,1.5,2) {
        New-ItemProperty $key LanguageZH -PropertyType DWord -Value 1 -Force | Out-Null
        $proc=Start-Process $control -ArgumentList ('/scale='+$scale.ToString([cultureinfo]::InvariantCulture)) -PassThru
        $win=[IntPtr]::Zero
        try {
            Await-Control 'control center' { [ControlTest]::IsWindowVisible([ControlTest]::Find('LonghornControlWnd')) }
            $panel=[ControlTest]::Find('LonghornControlWnd')
            Await-Control 'DPI layout' { [ControlTest]::Size($panel,$scale) }
            foreach($tab in 91,92,93,90) {
                Click-Control $tab
                $id=@(912,1000,932,980)[$tab-90]
                Await-Control "tab $tab" { [ControlTest]::IsWindowVisible([ControlTest]::GetDlgItem($panel,$id)) }
                if ($tab -eq 93) {
                    foreach($button in 981,982,983,984) {
                        Click-Control $button
                        Await-Control 'grouping setting' { (Get-ItemProperty $key).TaskGrouping -eq ($button-981) }
                    }
                    Click-Control 980
                    Click-Control 980
                }
                if ($tab -eq 91) {
                    $before=[ControlTest]::SendMessage([ControlTest]::GetDlgItem($panel,1009),240,0,0)
                    foreach ($preset in 954,955) {
                        Click-Control $preset
                        foreach ($i in 1000..1008) {
                            $check=[ControlTest]::GetDlgItem($panel,$i)
                            if (![ControlTest]::IsWindowVisible($check) -or [ControlTest]::SendMessage($check,240,0,0).ToInt32() -ne ($preset-954)) {
                                throw "Preset $preset failed to update visible checkbox $i"
                            }
                        }
                        if ($before -ne [ControlTest]::SendMessage([ControlTest]::GetDlgItem($panel,1009),240,0,0)) {throw 'Unexpected taskbar change'}
                    }
                }
            }
            if (!(Test-Path "$env:LOCALAPPDATA\LonghornShell\License\Apache-2.0.md")) {throw 'License missing'}
            Click-Control 914
            $title=([string][char]0x8BBE)+[char]0x7F6E
            Await-Control 'Chinese Settings' { [ControlTest]::IsWindowVisible([ControlTest]::FindWindow('LonghornExplorer',$title)) }
            $win=[ControlTest]::FindWindow('LonghornExplorer',$title)
            Click-Control 902
            Await-Control 'live English switch' { [ControlTest]::FindWindow('LonghornExplorer','Settings') -eq $win }
            if ([ControlTest]::Find('LonghornPortableTaskbar') -ne [IntPtr]::Zero) {throw 'Unexpected shell launch'}
            Write-Host "PASS Control $scale, four tabs and both presets, zh-CN -> English in same Settings window"
        } finally {
            if ($win -ne [IntPtr]::Zero) {[void][ControlTest]::PostMessage($win,16,0,0)}
            [void]$proc.CloseMainWindow()
            if (!$proc.WaitForExit(5000)) {throw 'Control did not exit'}
            Await-Control 'Settings closed' { [ControlTest]::Find('LonghornExplorer') -eq [IntPtr]::Zero }
        }
    }
} finally {
    foreach($name in $saved.Keys) {
        if ($null -eq $saved[$name]) {Remove-ItemProperty $key $name -ErrorAction SilentlyContinue}
        else {Set-ItemProperty $key $name $saved[$name]}
    }
    if ($null -eq $old) {Remove-ItemProperty $key LanguageZH -ErrorAction SilentlyContinue}
    else {Set-ItemProperty $key LanguageZH $old}
}
