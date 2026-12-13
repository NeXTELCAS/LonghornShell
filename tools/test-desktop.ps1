# Disposable Windows 11 VM only. Requires a clean interactive session.
param([Parameter(Mandatory)][string]$Shell,[switch]$DisposableVM)
if (!$DisposableVM) { throw 'Use -DisposableVM only on a clean test account. This sends keystrokes and stops the test shell.' }
$Shell = (Resolve-Path -LiteralPath $Shell).Path
$ErrorActionPreference='Stop'
if (!('JadeTest' -as [type])) {
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public class JadeTest {
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string cls,string title);
    public static IntPtr Find(string cls){ return FindWindow(cls,null); }
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr GetProp(IntPtr h,string key);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h,StringBuilder b,int len);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h,StringBuilder b,int len);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h,int id);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,int m,IntPtr w,IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeout(IntPtr h,int m,IntPtr w,IntPtr l,int flags,int timeout,out IntPtr result);
    [StructLayout(LayoutKind.Sequential)] struct Bar { public int size; public IntPtr hwnd; public int msg, edge, x, y, r, b; public IntPtr data; }
    [DllImport("shell32.dll")] static extern UIntPtr SHAppBarMessage(int m,ref Bar b);
    public static uint State() {
        Bar b=new Bar(); b.size=Marshal.SizeOf(b); b.hwnd=FindWindow("Shell_TrayWnd", null);
        return SHAppBarMessage(4,ref b).ToUInt32();
    }
    public static bool Ping(IntPtr h) { IntPtr r; return SendMessageTimeout(h,0,IntPtr.Zero,IntPtr.Zero,2,1000,out r)!=IntPtr.Zero; }
    public static string Caption(IntPtr h) { var b=new StringBuilder(256);GetWindowText(h,b,256);return b.ToString(); }
    public static string ClassName(IntPtr h) { var b=new StringBuilder(256);GetClassName(h,b,256);return b.ToString(); }
}
'@
}
Add-Type -AssemblyName System.Windows.Forms
function Find-Class($cls){ [JadeTest]::Find($cls) }
function Visible($cls){ [JadeTest]::IsWindowVisible((Find-Class $cls)) }
function Wait-Until($label,[scriptblock]$cond,[int]$ms=8000){
    $w=[Diagnostics.Stopwatch]::StartNew()
    do {
        if (& $cond) {return}
        Start-Sleep -Milliseconds 50
    } while($w.ElapsedMilliseconds -lt $ms)
    $fg=[JadeTest]::GetForegroundWindow()
    throw "Timeout $label foreground=$([JadeTest]::ClassName($fg)) / $([JadeTest]::Caption($fg))"
}
function Key([byte]$vk,[int]$flags){
    [JadeTest]::keybd_event($vk,0,$flags,[UIntPtr]::Zero)
    Start-Sleep -Milliseconds 35
}
function Win-Key([int]$modifier,[int]$vk) {
    try {
        Key $modifier 1
        if ($vk) {Key $vk 0; Key $vk 0}
    } finally {
        Key $modifier 3
        if ($vk) {Key $vk 2}
    }
}
function Wait-Caption($caption){
    Wait-Until $caption {
        $h=[JadeTest]::GetForegroundWindow()
        [JadeTest]::ClassName($h) -eq 'LonghornExplorer' -and [JadeTest]::Caption($h) -match $caption
    }
    return [JadeTest]::GetForegroundWindow()
}
function Keys($s){[Windows.Forms.SendKeys]::SendWait($s);Start-Sleep -Milliseconds 90}
function Close-Folders {
    for ($i=0; $i -lt 30; $i++) {
        $h=Find-Class LonghornExplorer
        if(!$h.ToInt64()){return}
        [void][JadeTest]::PostMessage($h,16,0,0)
        Start-Sleep -Milliseconds 200
    }
    throw 'Cannot close test windows'
}
function Run-Once($options){
    $p=Start-Process $Shell -ArgumentList $options -PassThru
    if(!$p.WaitForExit(10000) -or $p.ExitCode){throw "Failed $options"}
}
function Check-Desktop {
    Wait-Until 'taskbar recovery' { (Visible Shell_TrayWnd) -and !(Visible LonghornPortableTaskbar) -and [JadeTest]::State() -eq $state }
    Write-Host "Restored taskbar, state=$state"
}
function Start-Desktop {
    $p=Start-Process $Shell -ArgumentList '/start' -PassThru
    Wait-Until 'start' { (Visible LonghornPortableTaskbar) -and !(Visible Shell_TrayWnd) } 15000
    Write-Host "Desktop PID=$($p.Id), native state=$([JadeTest]::State()), Sidebar=$(Visible LonghornSidebar)"
    Start-Sleep -Milliseconds 600
    return $p
}
if((Find-Class LonghornExplorer).ToInt64() -or (Find-Class LonghornPortableTaskbar).ToInt64() -or !(Visible Shell_TrayWnd)) { throw 'Need clean Windows desktop' }
$state=[JadeTest]::State()
$pc='^(This PC|Computer)$'
try {
    $controller=Start-Process (Join-Path (Split-Path $Shell) 'LonghornControl.exe') -PassThru
    try {
        Wait-Until 'Longhorn Control' { [JadeTest]::FindWindow('LonghornControlWnd','Longhorn Control').ToInt64() -ne 0 }
        $panel=[JadeTest]::FindWindow('LonghornControlWnd','Longhorn Control')
        Start-Sleep -Milliseconds 800
        $offer=[JadeTest]::FindWindow('#32770','Longhorn 4074')
        if ($offer.ToInt64()) {
            [void][JadeTest]::PostMessage($offer,16,0,0)
            Wait-Until 'dismiss pack offer' { ![JadeTest]::IsWindowVisible($offer) }
        }
        Check-Desktop
        if(!( [JadeTest]::GetDlgItem($panel,932).ToInt64() )){ throw 'Missing Import ZIP' }
        $second=Start-Process $Shell -PassThru
        if(!$second.WaitForExit(6000)){throw 'Duplicate controller'}
        Check-Desktop
        Write-Host 'PASS default launch and duplicate launch leave Windows unchanged'
        foreach($id in 912,913){
            $btn=[JadeTest]::GetDlgItem($panel,$id)
            if(!$btn.ToInt64()){throw "Missing button $id"}
            [void][JadeTest]::PostMessage($btn,245,0,0)
            if($id -eq 912){
                Wait-Until 'GUI start' { (Visible LonghornPortableTaskbar) -and !(Visible Shell_TrayWnd) } 15000
                Start-Sleep -Milliseconds 1000
                Start-Process $Shell
                Wait-Until 'show controller' { [JadeTest]::GetForegroundWindow() -eq $panel }
            } else {
                Check-Desktop
                Start-Sleep -Milliseconds 1800
            }
        }
        Write-Host 'PASS GUI start, reopen and restore'
    } finally {
        if(!$controller.HasExited){[void]$controller.CloseMainWindow()}
    }
    if(!$controller.WaitForExit(5000)){ throw 'Control panel did not close' }
    Check-Desktop
    $shellProcess=Start-Desktop
    Start-Process $Shell -ArgumentList '/start'
    Wait-Until StartMenu { (Visible LonghornStart) -and [JadeTest]::ClassName([JadeTest]::GetForegroundWindow()) -eq 'LonghornStart' }
    Start-Sleep -Milliseconds 700
    Keys '{ESC}'
    Wait-Until CloseMenu {!(Visible LonghornStart)}
    Write-Host 'PASS second launch Start and Escape'
    Win-Key 91 73
    $settings=Wait-Caption '^Settings$'
    Keys '^f'
    Keys 'display'
    Keys '%{F4}'
    Wait-Until 'Alt+F4 from Settings search' { !(Find-Class LonghornExplorer).ToInt64() }
    Write-Host 'PASS Alt+F4 from Settings search'
    Win-Key 91 73
    $settings=Wait-Caption '^Settings$'
    Win-Key 92 69
    $folder=Wait-Caption $pc
    Win-Key 92 73
    if ($settings -ne (Wait-Caption '^Settings$')) {throw 'duplicate Settings'}
    Win-Key 91 69
    $win=Wait-Caption $pc
    if ($folder -eq $win) {throw 'duplicate folder handle'}
    Write-Host 'PASS Win+I / Win+E both modifier keys and repeat'
    Keys '^l'
    Keys 'c:\windows'
    Keys '{ENTER}'
    if($win -ne (Wait-Caption '^Windows$')){throw 'folder window changed'}
    Keys '^t'
    [void](Wait-Caption $pc)
    $samples=@()
    for($i=0;$i -lt 20;$i++){
        $timer=[Diagnostics.Stopwatch]::StartNew()
        [Windows.Forms.SendKeys]::SendWait('^{TAB}')
        $expected=if($i%2){$pc}else{'^Windows$'}
        if($win -ne (Wait-Caption $expected) -or ![JadeTest]::Ping($win)){throw 'stalled during tab switch'}
        $samples+=$timer.ElapsedMilliseconds
        Start-Sleep -Milliseconds 60
    }
    Write-Host "PASS 20 Ctrl+Tab including title and WM_NULL (ms) $samples"
    Keys '^w'
    [void](Wait-Caption '^Windows$')
    Keys '%{LEFT}'
    [void](Wait-Caption $pc)
    Keys '%{RIGHT}'
    [void](Wait-Caption '^Windows$')
    Write-Host 'PASS Ctrl+L / Ctrl+T / Ctrl+W and navigation history'
    Keys '^l'
    Keys 'c:\windows\system32'
    $loadTimer=[Diagnostics.Stopwatch]::StartNew()
    Keys '{ENTER}'
    [void](Wait-Caption '^System32$')
    $samples=@()
    $count=0
    for($i=0;$i -lt 100;$i++){
        if(!$count){
            $count=[JadeTest]::GetProp($win,'LonghornItemCount').ToInt64()
            if($count){ Write-Host "System32 items=$count ready at $($loadTimer.ElapsedMilliseconds) ms" }
        }
        $timer=[Diagnostics.Stopwatch]::StartNew()
        if(![JadeTest]::Ping($win)){throw 'stalled opening System32'}
        $samples+=$timer.ElapsedMilliseconds
        Start-Sleep -Milliseconds 50
    }
    Write-Host "PASS System32, 100 WM_NULL samples max=$((($samples | Measure-Object -Maximum).Maximum)) ms"
    if(!$count){
        Wait-Until 'large directory listing' { [JadeTest]::GetProp($win,'LonghornItemCount').ToInt64() -gt 1000 } 30000
        Write-Host "System32 ready at $($loadTimer.ElapsedMilliseconds) ms"
    }
    Keys '{F5}'
    Close-Folders
    Start-Sleep -Milliseconds 500
    $fixture=Join-Path $env:TEMP ('LhQa'+[guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory "$fixture\seed" -Force|Out-Null
    Start-Process $Shell -ArgumentList ('/explorer "'+$fixture+'"')
    $testWin=Wait-Caption 'LhQa'
    Wait-Until 'test directory ready' { [JadeTest]::GetProp($testWin,'LonghornItemCount').ToInt64() -eq 1 }
    Keys '{HOME}'
    Keys '{F2}'
    Keys 'renamed'
    Keys '{ENTER}'
    Wait-Until 'rename' {Test-Path "$fixture\renamed"}
    New-Item -ItemType Directory "$fixture\another"|Out-Null
    Wait-Until 'live refresh' { [JadeTest]::GetProp($testWin,'LonghornItemCount').ToInt64() -eq 2 }
    Close-Folders
    Remove-Item -LiteralPath $fixture -Recurse -Force
    Write-Host 'PASS F2 and external file change notification'
    Start-Process $Shell -ArgumentList '/cpl'
    [void](Wait-Caption 'Control Panel')
    Start-Sleep -Milliseconds 1800
    Close-Folders
    Write-Host 'PASS refresh, close while loading, Control Panel'
    Run-Once '/exit'
    Check-Desktop
    if(!$shellProcess.WaitForExit(5000)){throw 'process did not exit'}
    $again=Start-Desktop
    $again.Kill()
    $again.WaitForExit()
    Run-Once '/restore'
    Check-Desktop
    Write-Host 'PASS forced stop and /restore'
} finally {
    Close-Folders
    if ((Find-Class LonghornPortableTaskbar).ToInt64() -or !(Visible Shell_TrayWnd) -or [JadeTest]::State() -ne $state) { Run-Once '/restore' }
}
