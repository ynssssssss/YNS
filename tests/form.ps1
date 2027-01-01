# Exercise only controls of the child process created by the ledger test.
param([Parameter(Mandatory)]$Window,[Parameter(Mandatory)][string]$Workspace,[switch]$Contacts)
$ErrorActionPreference='Stop'
if (!('YnsFormTest' -as [type])) {
    Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class YnsFormTest {
    [DllImport("user32.dll")]
    public static extern IntPtr FindWindowExW(IntPtr parent,IntPtr after,
        [MarshalAs(UnmanagedType.LPWStr)]string className,IntPtr title);
    [DllImport("user32.dll")]
    static extern uint GetWindowThreadProcessId(IntPtr handle,out uint pid);
    public static IntPtr Find(int process){
        IntPtr h=IntPtr.Zero;
        while((h=FindWindowExW(IntPtr.Zero,h,"YnsForm3",IntPtr.Zero))!=IntPtr.Zero){
            uint pid;
            GetWindowThreadProcessId(h,out pid);
            if(pid==process)return h;
        }
        throw new Exception("No YnsForm3 for child process");
    }
    [DllImport("user32.dll")]
    public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll", EntryPoint="SendMessageTimeoutW", CharSet=CharSet.Unicode)]
    static extern IntPtr Send(IntPtr h, uint message, IntPtr w, string body, uint flags, uint timeout, out IntPtr result);
    [DllImport("user32.dll", EntryPoint="SendMessageTimeoutW", CharSet=CharSet.Unicode)]
    static extern IntPtr Read(IntPtr h, uint message, IntPtr w, StringBuilder body, uint flags, uint timeout, out IntPtr result);
    public static void Action(IntPtr h, int id, string text) {
        IntPtr result;
        uint message = text.Length == 0 ? 0xF5u : 0xCu;
        if (Send(GetDlgItem(h,id),message,IntPtr.Zero,text,2,3000,out result)==IntPtr.Zero)
            throw new Exception("Control did not respond");
    }
    public static string Panel(IntPtr h) {
        IntPtr result;
        var body = new StringBuilder(4096);
        if (Read(GetDlgItem(h,12),0xDu,(IntPtr)4096,body,2,3000,out result)==IntPtr.Zero)
            throw new Exception("Could not read results");
        return body.ToString();
    }
}
"@
}
$handle=[YnsFormTest]::Find($Window.Id)
if($Contacts){
    [YnsFormTest]::Action($handle,20,'Ada')
    [YnsFormTest]::Action($handle,21,'ada@example.org')
    [YnsFormTest]::Action($handle,22,'Engineering')
    [YnsFormTest]::Action($handle,1,'')
    if([YnsFormTest]::Panel($handle) -notmatch 'ada@example.org +Engineering'){throw 'Contact missing'}
    [YnsFormTest]::Action($handle,20,'Grace')
    [YnsFormTest]::Action($handle,2,'')
    if([YnsFormTest]::Panel($handle) -notmatch 'Contacts +/ +0'){throw 'Contact search failed'}
    [YnsFormTest]::Action($handle,3,'')
    if([YnsFormTest]::Panel($handle) -notmatch 'Ada'){throw 'Contact list failed'}
    'Desktop contacts passed'
    return
}
if([YnsFormTest]::Panel($handle) -notmatch '1350'){throw 'Existing entries missing'}
[YnsFormTest]::Action($handle,10,'Transit')
[YnsFormTest]::Action($handle,11,'150')
[YnsFormTest]::Action($handle,1,'')
$chart=[YnsFormTest]::Panel($handle)
if($chart -notmatch '1500' -or $chart -notmatch 'Transit +150 ct +##'){throw "Chart mismatch $chart"}
[YnsFormTest]::Action($handle,2,'')
if([IO.File]::ReadAllText("$Workspace\expenses.csv") -notmatch 'Transit,150'){throw 'Export failed'}
[YnsFormTest]::Action($handle,3,'')
if([YnsFormTest]::Panel($handle) -notmatch '1500'){throw 'Refresh failed'}
'Desktop add, chart, CSV and refresh passed'
