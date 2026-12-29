#requires -Version 5.1
<#
.SYNOPSIS
  Sends a real CTRL+BREAK event to a live no-dialog WhisperDesktop job.
.DESCRIPTION
  Run against a sufficiently long local recording. The target starts in its own
  console process group; after an incomplete progress JSONL event this harness
  waits for a configurable settle interval, verifies the process is still alive,
  then sends CTRL+BREAK and requires exit 130 and complete output/audit cleanup.
  Model weights are never downloaded or copied.
#>
[CmdletBinding()]
param(
    [string]$ExePath,
    [string]$ModelPath,
    [string]$AudioPath,
    [string[]]$PrefixArguments = @(),
    [switch]$ValidateOnly,
    [ValidateSet('builtin','auto-vulkan','whispercpp-vulkan','transcribecpp-vulkan','whispercpp-cuda','transcribecpp-cuda')][string]$Engine='builtin',
    [ValidatePattern('^[A-Za-z]{2,3}$')][string]$Language='en',
    [string]$EvidenceDirectory=(Join-Path $env:TEMP ('WhisperDesktop-cancel-'+[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss'))),
    [ValidateRange(30,7200)][int]$StartupTimeoutSeconds=180,
    [ValidateRange(30,7200)][int]$CompletionTimeoutSeconds=180,
    [ValidateRange(0,30)][int]$ProgressSettleSeconds=3
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
function Read-SharedText([string]$Path) {
    $stream = [System.IO.File]::Open($Path, [System.IO.FileMode]::Open, [System.IO.FileAccess]::Read, [System.IO.FileShare]::ReadWrite)
    try {
        $reader = [System.IO.StreamReader]::new($stream)
        try { return $reader.ReadToEnd() }
        finally { $reader.Dispose() }
    }
    finally { $stream.Dispose() }
}

function Quote-WindowsArgument([string]$Value){
    $b=New-Object Text.StringBuilder
    [void]$b.Append('"')
    $slashes=0
    foreach($ch in $Value.ToCharArray()){
        if($ch -eq [char]92){$slashes++;continue}
        if($ch -eq [char]34){
            if($slashes -gt 0){[void]$b.Append(('\'*(2*$slashes)))}
            [void]$b.Append('\"');$slashes=0;continue
        }
        if($slashes -gt 0){[void]$b.Append(('\'*$slashes));$slashes=0}
        [void]$b.Append($ch)
    }
    if($slashes -gt 0){[void]$b.Append(('\'*(2*$slashes)))}
    [void]$b.Append('"')
    return $b.ToString()
}

if(-not ('WhisperDesktopCtrlBreakNative' -as [type])){
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class WhisperDesktopCtrlBreakNative {
 [StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode)]
 struct SI { public int cb; public string reserved,desktop,title; public int x,y,xs,ys,xc,yc,fill,flags; public short show,reserved2; public IntPtr reservedPtr,input,output,error; }
 [StructLayout(LayoutKind.Sequential)]
 struct PI { public IntPtr process,thread; public uint pid,tid; }
 [StructLayout(LayoutKind.Sequential)]
 struct SA { public int length; public IntPtr descriptor; [MarshalAs(UnmanagedType.Bool)] public bool inherit; }
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern IntPtr CreateFile(string n,uint a,uint s,ref SA sa,uint c,uint f,IntPtr t);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool CloseHandle(IntPtr h);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern bool CreateProcess(string app,StringBuilder cmd,IntPtr pa,IntPtr ta,bool inherit,uint flags,IntPtr env,string cwd,ref SI si,out PI pi);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool GenerateConsoleCtrlEvent(uint e,uint group);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool SetConsoleCtrlHandler(IntPtr h,bool add);
 [DllImport("kernel32.dll",SetLastError=true)] static extern IntPtr GetConsoleWindow();
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool AllocConsole();
 [DllImport("kernel32.dll",SetLastError=true)] static extern IntPtr GetStdHandle(int id);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool SetStdHandle(int id,IntPtr handle);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool GetHandleInformation(IntPtr handle,out uint flags);
 static bool ValidHandle(IntPtr h){uint flags;return h!=IntPtr.Zero&&h!=new IntPtr(-1)&&GetHandleInformation(h,out flags);}
 public static bool EnsureConsole(){
  if(GetConsoleWindow()!=IntPtr.Zero)return true;
  IntPtr input=GetStdHandle(-10),output=GetStdHandle(-11),error=GetStdHandle(-12);
  bool keepInput=ValidHandle(input),keepOutput=ValidHandle(output),keepError=ValidHandle(error);
  if(!AllocConsole())return Marshal.GetLastWin32Error()==5;
  if(keepInput&&!SetStdHandle(-10,input))return false;
  if(keepOutput&&!SetStdHandle(-11,output))return false;
  if(keepError&&!SetStdHandle(-12,error))return false;
  return true;
 }
 [DllImport("kernel32.dll",SetLastError=true)] static extern uint WaitForSingleObject(IntPtr h,uint ms);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool GetExitCodeProcess(IntPtr h,out uint code);
 public static uint Launch(string exe,string cmd,string cwd,string stdout,string stderr,out IntPtr process,out int errorCode) {
  process=IntPtr.Zero;errorCode=0;SA sa=new SA();sa.length=Marshal.SizeOf(typeof(SA));sa.inherit=true;
  IntPtr o=CreateFile(stdout,0x40000000,3,ref sa,2,0x80,IntPtr.Zero);if(o==new IntPtr(-1)){errorCode=Marshal.GetLastWin32Error();return 0;}
  IntPtr e=CreateFile(stderr,0x40000000,3,ref sa,2,0x80,IntPtr.Zero);if(e==new IntPtr(-1)){errorCode=Marshal.GetLastWin32Error();CloseHandle(o);return 0;}
  IntPtr i=CreateFile("NUL",0x80000000,3,ref sa,3,0x80,IntPtr.Zero);if(i==new IntPtr(-1)){errorCode=Marshal.GetLastWin32Error();CloseHandle(o);CloseHandle(e);return 0;}
  SI si=new SI();si.cb=Marshal.SizeOf(typeof(SI));si.flags=0x100;si.input=i;si.output=o;si.error=e;
  PI pi;bool ok=CreateProcess(exe,new StringBuilder(cmd),IntPtr.Zero,IntPtr.Zero,true,0x200,IntPtr.Zero,cwd,ref si,out pi);
  if(!ok)errorCode=Marshal.GetLastWin32Error();CloseHandle(i);CloseHandle(o);CloseHandle(e);
  if(!ok)return 0;CloseHandle(pi.thread);process=pi.process;return pi.pid;
 }
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool TerminateProcess(IntPtr h,uint code);
 public static void Terminate(IntPtr h){if(h!=IntPtr.Zero)TerminateProcess(h,0xC000013A);}
 public static bool SendBreak(uint group){if(!SetConsoleCtrlHandler(IntPtr.Zero,true))return false;try{return GenerateConsoleCtrlEvent(1,group);}finally{SetConsoleCtrlHandler(IntPtr.Zero,false);}}
 public static bool Exited(IntPtr h){return WaitForSingleObject(h,0)==0;}
 public static bool Wait(IntPtr h,uint ms){return WaitForSingleObject(h,ms)==0;}
 public static uint Code(IntPtr h){uint c;if(!GetExitCodeProcess(h,out c))throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());return c;}
 public static void Close(IntPtr h){if(h!=IntPtr.Zero)CloseHandle(h);}
}
'@
}

if(-not [WhisperDesktopCtrlBreakNative]::EnsureConsole()){throw "Could not ensure a console for CTRL+BREAK delivery: Win32 $([Runtime.InteropServices.Marshal]::GetLastWin32Error())"}
if($ValidateOnly){
    Write-Host 'Headless cancellation native helper compiled successfully.'
    return
}
if([string]::IsNullOrWhiteSpace($ExePath) -or [string]::IsNullOrWhiteSpace($ModelPath) -or [string]::IsNullOrWhiteSpace($AudioPath)){
    throw 'ExePath, ModelPath and AudioPath are required unless -ValidateOnly is used.'
}
$exe=(Resolve-Path -LiteralPath $ExePath).Path
$model=(Resolve-Path -LiteralPath $ModelPath).Path
$audio=(Resolve-Path -LiteralPath $AudioPath).Path
$evidence=[IO.Path]::GetFullPath($EvidenceDirectory)
New-Item -ItemType Directory -Path $evidence -Force | Out-Null
$out=Join-Path $evidence 'cancelled.srt'
$stdout=Join-Path $evidence 'cancelled.stdout.jsonl'
$stderr=Join-Path $evidence 'cancelled.stderr.txt'
if(Test-Path -LiteralPath $out){throw "Refusing to overwrite $out"}
$arguments=@($PrefixArguments)+@('--input',$audio,'--output',$out,'--format','srt','--engine',$Engine,'--language',$Language,'--model',$model,'--no-vad','--no-audio-verification')
$cmd=(Quote-WindowsArgument $exe)+' '+(($arguments|ForEach-Object{Quote-WindowsArgument $_}) -join ' ')
$handle=[IntPtr]::Zero;$launchError=0
$group=[WhisperDesktopCtrlBreakNative]::Launch($exe,$cmd,(Split-Path -Parent $exe),$stdout,$stderr,[ref]$handle,[ref]$launchError)
if($group -eq 0){throw "CreateProcess failed: Win32 $launchError"}
$sent=$false;$exit=$null;$progressFractionAtSignal=$null;$processAliveAfterSettle=$false;$signalElapsedSeconds=$null
try{
 $watch=[Diagnostics.Stopwatch]::StartNew()
 while($watch.Elapsed.TotalSeconds -lt $StartupTimeoutSeconds){
  if([WhisperDesktopCtrlBreakNative]::Exited($handle)){throw "Process exited before live progress; use longer audio. Exit $([WhisperDesktopCtrlBreakNative]::Code($handle))."}
  if(Test-Path -LiteralPath $stdout){
   $text=Read-SharedText $stdout
   $progressEvent = $null
   foreach($line in ($text -split '\r?\n')){
    if([string]::IsNullOrWhiteSpace($line)){continue}
    try{
     $candidate=ConvertFrom-Json -InputObject $line -ErrorAction Stop
     if($candidate.type -eq 'progress' -and $null -ne $candidate.fraction -and [double]$candidate.fraction -lt 1.0){
      $progressEvent=$candidate
      break
     }
    }catch{}
   }
   if($null -ne $progressEvent){
    $progressFractionAtSignal=[double]$progressEvent.fraction
    if($ProgressSettleSeconds -gt 0){Start-Sleep -Seconds $ProgressSettleSeconds}
    $processAliveAfterSettle=-not [WhisperDesktopCtrlBreakNative]::Exited($handle)
    if(-not $processAliveAfterSettle){
     throw "Process completed during the $ProgressSettleSeconds-second settle interval after progress fraction $progressFractionAtSignal; use a longer recording."
    }
    $signalElapsedSeconds=[Math]::Round($watch.Elapsed.TotalSeconds,2)
    $sent=[WhisperDesktopCtrlBreakNative]::SendBreak([uint32]$group)
    if(-not $sent){throw "CTRL+BREAK failed: Win32 $([Runtime.InteropServices.Marshal]::GetLastWin32Error())"}
    break
   }
  }
  Start-Sleep -Milliseconds 100
 }
 if(-not $sent){throw "No live progress/segment event within $StartupTimeoutSeconds seconds. See $stdout and $stderr"}
 if(-not [WhisperDesktopCtrlBreakNative]::Wait($handle,[uint32]($CompletionTimeoutSeconds*1000))){throw "Process did not stop within $CompletionTimeoutSeconds seconds after CTRL+BREAK"}
 $exit=[WhisperDesktopCtrlBreakNative]::Code($handle)
}finally{if($handle -ne [IntPtr]::Zero -and -not [WhisperDesktopCtrlBreakNative]::Exited($handle)){[WhisperDesktopCtrlBreakNative]::Terminate($handle);[void][WhisperDesktopCtrlBreakNative]::Wait($handle,5000)};[WhisperDesktopCtrlBreakNative]::Close($handle)}
$raw=if(Test-Path -LiteralPath $stdout){Read-SharedText $stdout}else{''}
$events=@()
foreach($line in ($raw -split '\r?\n')){if([string]::IsNullOrWhiteSpace($line)){continue};try{$events+=(ConvertFrom-Json -InputObject $line -ErrorAction Stop)}catch{throw "Non-JSON stdout; inspect $stdout"}}
$results=@($events|Where-Object{$_.type -eq 'result'})
if($exit -ne 130){throw "Expected exit 130 after CTRL+BREAK; got $exit. See $stdout and $stderr"}
if($results.Count -ne 1){throw "Expected one result event; found $($results.Count). See $stdout"}
if($results[0].transcriptPublished){throw 'Cancelled job reported transcriptPublished=true'}
if(Test-Path -LiteralPath $out){throw 'Cancelled job left a final transcript'}
$stagingPattern=[IO.Path]::GetFileName($out)+'.part.*'
$stagingArtifacts=@(Get-ChildItem -LiteralPath (Split-Path -Parent $out) -Filter $stagingPattern -File -Force -ErrorAction Stop)
if($stagingArtifacts.Count -gt 0){$names=($stagingArtifacts|ForEach-Object{$_.Name}) -join ', ';throw "Cancelled job left output staging artifacts: $names"}
$auditPath=$out+'.audit.txt'
if(Test-Path -LiteralPath $auditPath){throw 'Cancelled job left a published audit sidecar'}
if(Test-Path -LiteralPath ($auditPath+'.writing')){throw 'Cancelled job left an audit sidecar writing file'}
$report=[ordered]@{schema=1;engine=$Engine;language=$Language;modelFile=[IO.Path]::GetFileName($model);audioFile=[IO.Path]::GetFileName($audio);processGroupId=$group;controlEvent='CTRL_BREAK_EVENT';signalSent=$sent;progressFractionAtSignal=$progressFractionAtSignal;progressSettleSeconds=$ProgressSettleSeconds;processAliveAfterSettle=$processAliveAfterSettle;signalElapsedSeconds=$signalElapsedSeconds;processExitCode=$exit;transcriptPublished=[bool]$results[0].transcriptPublished;finalOutputAbsent=$true;stagingArtifactsAbsent=$true;finalAuditAbsent=$true;jsonEventTypes=@($events|ForEach-Object{$_.type});stdout=$stdout;stderr=$stderr}
$reportPath=Join-Path $evidence 'headless-cancellation-report.json'
$report|ConvertTo-Json -Depth 8|Set-Content -LiteralPath $reportPath -Encoding UTF8
Write-Host 'HEADLESS CTRL+BREAK CANCELLATION PASSED'
Write-Host "Evidence report: $reportPath"
