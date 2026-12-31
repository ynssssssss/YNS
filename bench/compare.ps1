# Compare short-lived processes, including startup, runtime initialization and I/O.
param([ValidateRange(3,99)][int]$Rounds=12,[switch]$ChecksOnly)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$work="$root\build\compare-$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Force $work | Out-Null
$tools=if($env:YNS_DESKTOP){$env:YNS_DESKTOP}else{"$root\.tools\desktop"}
$vc="$tools\Contents\VC\Tools\MSVC\14.44.35207"
$cl="$vc\bin\Hostx64\x64\cl.exe"
$sdk="$tools\c"
$inc="$sdk\Include\10.0.26100.0"
$cs="$env:SystemRoot\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
$node=(Get-Command node.exe).Source
$agent="$root\build\ynsc\agent.exe"
$old=@($env:Path,$env:INCLUDE,$env:LIB)
$utf8=[Text.UTF8Encoding]::new($false)
function Invoke-Sample($exe,$arguments,[byte[]]$payload){
    $psi=[Diagnostics.ProcessStartInfo]::new()
    $psi.FileName=$exe
    $psi.Arguments=$arguments
    $psi.WorkingDirectory=$work
    $psi.UseShellExecute=$false
    $psi.CreateNoWindow=$true
    $psi.RedirectStandardInput=$true
    $psi.RedirectStandardOutput=$true
    $proc=[Diagnostics.Process]::Start($psi)
    try {
        if($payload.Length){$proc.StandardInput.BaseStream.Write($payload,0,$payload.Length)}
        $proc.StandardInput.Close()
        $task=$proc.StandardOutput.ReadToEndAsync()
        if(!$proc.WaitForExit(30000)){$proc.Kill();throw 'Timeout'}
        if($proc.ExitCode){throw "Process failed $exe $arguments $($task.Result)"}
        return $task.Result.Trim()
    } finally {$proc.Dispose()}
}
function Get-Report($name,$samples){
    $medians=[ordered]@{}
    foreach($key in $samples.Keys){
        $sorted=@($samples[$key]|Sort-Object)
        $mid=[int][Math]::Floor($sorted.Length/2)
        $medians[$key]=[Math]::Round(($sorted[$mid]+$sorted[$mid-1+($sorted.Length%2)])/2,4)
    }
    Write-Host "$name $(ConvertTo-Json $medians -Compress)"
    return [ordered]@{name=$name;medianMs=$medians;samples=$samples}
}
Push-Location $work
try {
    $env:Path="$vc\bin\Hostx64\x64;$env:Path"
    $env:INCLUDE="$vc\include;$inc\ucrt;$inc\shared;$inc\um"
    $env:LIB="$vc\lib\x64;$sdk\ucrt\x64;$sdk\um\x64"
    $report=[ordered]@{host=[Environment]::OSVersion.VersionString;cpu=$env:PROCESSOR_IDENTIFIER;node=(& $node -v);msvc=(Get-Item $cl).VersionInfo.FileVersion;csc=(Get-Item $cs).VersionInfo.FileVersion;results=@()}
    if(!(Test-Path $agent)){ & "$root\ynsc.cmd" agent; if($LASTEXITCODE){throw 'Agent build failed'} }
    foreach($count in 0,1000){
        $extra=foreach($i in 1..$count){if($count){"fn extra$i(n: u64) -> u64 { n + $i }"}}
        $yns=($extra -join [Environment]::NewLine)
        $cpp=$yns -replace 'fn (\w+)\(n: u64\) -> u64 \{ n \+ (\d+) \}','u64 $1(u64 n){return n + $2;}'
        $js=$yns -replace 'fn (\w+)\(n: u64\) -> u64 \{ n \+ (\d+) \}','function $1(n){return n + $2}'
        $psi=[Diagnostics.ProcessStartInfo]::new()
        $psi.FileName=$agent
        $psi.Arguments='serve'
        $psi.WorkingDirectory=$work
        $psi.UseShellExecute=$false
        $psi.CreateNoWindow=$true
        $psi.RedirectStandardInput=$true
        $psi.RedirectStandardOutput=$true
        $session=[Diagnostics.Process]::Start($psi)
        $samples=[ordered]@{yns=@();cpp=@();node=@();resident=@()}
        $keys=@($samples.Keys)
        try{
            for($i=0;$i -lt ($Rounds+3);$i++){
                $n=2+$i
                [IO.File]::WriteAllText("$work\edit.yns","fn inc(n:u64)->u64{ n + $n } fn twice(n:u64)->u64{inc(inc(n))} "+$yns,$utf8)
                [IO.File]::WriteAllText("$work\edit.cpp","using u64=unsigned long long; u64 inc(u64 n){return n+$n;} u64 twice(u64 n){return inc(inc(n));} "+$cpp,$utf8)
                [IO.File]::WriteAllText("$work\edit.cjs","function inc(n){return n+$n} function twice(n){return inc(inc(n))} "+$js,$utf8)
                for($j=0;$j -lt $keys.Count;$j++){
                    $key=$keys[($j+$i)%$keys.Count]
                    $timer=[Diagnostics.Stopwatch]::StartNew()
                    if($key -eq 'resident'){
                        $session.StandardInput.WriteLine('{"op":"check","file":"edit.yns"}')
                        $answer=$session.StandardOutput.ReadLine()
                    }elseif($key -eq 'yns'){$answer=Invoke-Sample $agent 'check edit.yns --json' $null}
                    elseif($key -eq 'cpp'){$answer=Invoke-Sample $cl '/nologo /std:c++17 /Zs edit.cpp' $null}
                    else{$answer=Invoke-Sample $node '--check edit.cjs' $null}
                    $timer.Stop()
                    if($key -in 'yns','resident'){
                        $response=$answer|ConvertFrom-Json
                        if(!$response.ok -or $response.checked.Count+$response.reused -ne $count+2){throw $answer}
                        if($key -eq 'resident' -and $i -and ($response.checked.Count -ne 1 -or $response.checked[0] -ne 'inc')){throw $answer}
                    }
                    if($i -ge 3){$samples[$key]+=$timer.Elapsed.TotalMilliseconds}
                }
            }
        }finally{
            $session.StandardInput.Close()
            if(!$session.WaitForExit(5000)){$session.Kill()}
            $session.Dispose()
        }
        $report.results+=Get-Report "edit-$($count+2)" $samples
    }
    if(!$ChecksOnly){
        & $cl /nologo /O2 /MT /std:c++17 /EHsc /D_CRT_SECURE_NO_WARNINGS "$PSScriptRoot\other\workloads.cpp" /Feworkloads.exe
        if($LASTEXITCODE){throw 'C++ build failed'}
        & $cs /nologo /optimize+ /platform:x64 /out:managed.exe "$PSScriptRoot\other\workloads.cs"
        if($LASTEXITCODE){throw 'C# build failed'}
        foreach($case in @(@('vectors',8000000,1020000000),@('recursion',36,14930352),@('primes',1000000,78498),@('text',500000,2000000))){
            $name,$count,$expected=$case
            $source="$PSScriptRoot\$name.yns"
            $binary=& "$root\yns.cmd" native $source
            if($LASTEXITCODE){throw "Failed building $name"}
            $text=if($name -eq 'text'){('Ada,Grace,Linus,Kay,Ken'+[char]10)*$count}else{"$count"+[char]10}
            $data=[Text.Encoding]::ASCII.GetBytes($text)
            $programs=[ordered]@{yns=@($binary,'');cpp=@("$work\workloads.exe",$name);csharp=@("$work\managed.exe",$name);node=@($node,('"'+$PSScriptRoot+'\other\workloads.cjs" '+$name))}
            $keys=@($programs.Keys)
            $samples=[ordered]@{}
            foreach($key in $keys){$samples[$key]=@()}
            for($i=0;$i -lt $Rounds+3;$i++){
                for($j=0;$j -lt $keys.Count;$j++){
                    $key=$keys[($i+$j)%$keys.Count]
                    $cmd=$programs[$key]
                    $timer=[Diagnostics.Stopwatch]::StartNew()
                    $answer=Invoke-Sample $cmd[0] $cmd[1] $data
                    $timer.Stop()
                    if($answer -cne [string]$expected){throw "$key $name expected $expected got $answer"}
                    if($i -ge 3){$samples[$key]+=$timer.Elapsed.TotalMilliseconds}
                }
            }
            $report.results+=Get-Report $name $samples
        }
    }
    $result=if($ChecksOnly){'check-samples.json'}else{'comparison.json'}
    [IO.File]::WriteAllText("$root\build\$result",($report|ConvertTo-Json -Depth 8),$utf8)
}finally{
    $env:Path,$env:INCLUDE,$env:LIB=$old
    Pop-Location
}
