# Standalone Windows driver. Uses the local Microsoft toolchain.
param(
    [ValidateSet('bootstrap','check','native','run','test','testbuild','cpp','agent','build')]
    [string]$Action = 'bootstrap',
    [string]$File,
    [Parameter(ValueFromRemainingArguments=$true)][string[]]$ProgramArgs
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$tools = $env:YNS_DESKTOP
if (!$tools) { $tools = "$root\.tools\desktop" }
$envCopy = @{}
foreach ($key in 'Path','INCLUDE','LIB','TMP','TEMP') {
    $envCopy[$key] = [Environment]::GetEnvironmentVariable($key,'Process')
}
function Get-YnsDigest([string]$FileName) {
    $hash = [Security.Cryptography.SHA256]::Create()
    try {
        return [BitConverter]::ToString($hash.ComputeHash([IO.File]::ReadAllBytes($FileName))).Replace('-','')
    } finally { $hash.Dispose() }
}
function Invoke-YnsCompile([string]$Source,[string]$Output,[string]$Mode) {
    if ($Mode -ne 'build') {
        $flags = @('/nologo','/std:c++17','/permissive-','/EHsc','/MT','/utf-8','/fp:precise','/bigobj','/D_CRT_SECURE_NO_WARNINGS',"/I$root\src",'/we4715')
        if ($Mode -eq 'check') {
            $flags += '/Zs'
            if($env:YNS_NO_CACHE -ne '1'){
                # Keep source declarations out of the PCH. Every edit still
                # translates all modules and checks all bodies, including tests.
                $code=[IO.File]::ReadAllText($Source)
                $prefix=[regex]::Match($code,'\A(?:#[^\n]*\n)+').Value
                if($prefix){
                    $header="$Source.prefix.hpp"
                    $pch="$Source.pch"
                    $name=[IO.Path]::GetFileName($header)
                    $incLine='#include "'+$name+'"'+[Environment]::NewLine
                    $utf8=[Text.UTF8Encoding]::new($false)
                    $inputs=@($PSCommandPath,$driver)
                    $inputs+=@(Get-ChildItem -Path "$root\src" -File -Recurse | Sort-Object FullName | ForEach-Object {$_.FullName})
                    $key=@($prefix,$env:INCLUDE,$env:CL,$env:_CL_,$Source) -join '|'
                    foreach($f in $inputs){$key+='|'+(Get-YnsDigest $f)}
                    $valid=(Test-Path -LiteralPath $pch) -and (Test-Path -LiteralPath "$pch.key") -and
                        (Test-Path -LiteralPath $header) -and [IO.File]::ReadAllText($header) -ceq $prefix -and
                        [IO.File]::ReadAllText("$pch.key") -ceq ($key+'|'+(Get-YnsDigest $pch))
                    if(!$valid){
                        [IO.File]::WriteAllText($header,$prefix,$utf8)
                        [IO.File]::WriteAllText("$Source.prefix.cpp",$incLine,$utf8)
                        $create=@($flags | Where-Object {$_ -ne '/Zs'})
                        $log=& $driver @create /c "/Yc$name" "/Fp$pch" "/Fo$Source.prefix.obj" "$Source.prefix.cpp" 2>&1
                        if($LASTEXITCODE){throw ($log -join [Environment]::NewLine)}
                        [IO.File]::WriteAllText("$pch.key",($key+'|'+(Get-YnsDigest $pch)),$utf8)
                    }
                    [IO.File]::WriteAllText("$Source.body.cpp",$incLine+$code.Substring($prefix.Length),$utf8)
                    $Source="$Source.body.cpp"
                    $flags+=@("/Yu$name","/Fp$pch")
                }
            }
        }
        else {
            $flags += @('/O2',"/Fo$Output.obj","/Fe$Output")
            if ($env:YNS_CPU -eq 'avx2') { $flags += '/arch:AVX2' }
        }
        $messages = & $driver @flags $Source 2>&1
        if ($LASTEXITCODE) { throw ($messages -join [Environment]::NewLine) }
        return
    }
    if (!(Test-Path -LiteralPath "$root\wasi.ps1")) { throw 'Missing wasi.ps1' }
    & "$root\wasi.ps1" $root $Source $Output
}
function Convert-YnsSource([string]$Compiler,[string]$InputFile,[string]$OutputFile,[string]$Mode) {
    $psi = [Diagnostics.ProcessStartInfo]::new()
    $psi.FileName = $Compiler
    $psi.Arguments = '"' + $InputFile + '" ' + $Mode
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.RedirectStandardOutput = $true
    $process = [Diagnostics.Process]::Start($psi)
    $stream = [IO.File]::Create($OutputFile)
    try { $process.StandardOutput.BaseStream.CopyTo($stream) } finally { $stream.Dispose() }
    $process.WaitForExit()
    if ($process.ExitCode) { throw "Translation failed for $InputFile" }
}
try {
    $vc = "$tools\Contents\VC\Tools\MSVC\14.44.35207"
    $driver = "$vc\bin\Hostx64\x64\cl.exe"
    if (!(Test-Path -LiteralPath $driver)) { throw 'Run setup-native.ps1 to install MSVC and the Windows SDK' }
    if (Test-Path -LiteralPath $driver) {
        $sdk = "$tools\c"
        $inc = "$sdk\Include\10.0.26100.0"
        $env:Path = "$vc\bin\Hostx64\x64;$env:Path"
        $env:INCLUDE = "$vc\include;$inc\ucrt;$inc\shared;$inc\um;$inc\winrt;$inc\cppwinrt;$env:INCLUDE"
        $env:LIB = "$vc\lib\x64;$sdk\ucrt\x64;$sdk\um\x64;$env:LIB"
    }
    $dir = "$root\build\ynsc"
    New-Item -ItemType Directory -Force $dir | Out-Null
    $env:TMP = $env:TEMP = $dir
    $compiler = "$dir\ynsc.exe"
    if ($Action -eq 'agent' -or $Action -eq 'bootstrap') {
        Invoke-YnsCompile "$root\agent\main.cpp" "$dir\agent.exe" agent
        if ($Action -eq 'agent') { return }
    }
    if ($Action -eq 'bootstrap' -or !(Test-Path -LiteralPath $compiler)) {
        $seed = "$root\bootstrap\seed.yns"
        Invoke-YnsCompile "$root\bootstrap\stage0.cpp" "$dir\seed.exe" bootstrap
        Convert-YnsSource "$dir\seed.exe" $seed "$dir\first.cpp" native
        Invoke-YnsCompile "$dir\first.cpp" "$dir\first.exe" bootstrap
        Convert-YnsSource "$dir\first.exe" $seed "$dir\second.cpp" native
        $digest = Get-YnsDigest "$dir\second.cpp"
        # A frozen older compiler may emit different code. Compare the two generations built from current source.
        Invoke-YnsCompile "$dir\second.cpp" "$dir\candidate.exe" bootstrap
        Convert-YnsSource "$dir\candidate.exe" $seed "$dir\third.cpp" native
        if ((Get-YnsDigest "$dir\third.cpp") -ne $digest) { throw 'Final stage output mismatch' }
        Copy-Item -LiteralPath "$dir\candidate.exe" -Destination $compiler -Force
        if ($Action -eq 'bootstrap') { "Verified $compiler $digest"; return }
    }
    if (!$File) { throw 'Specify a .yns entry file' }
    $entry = (Resolve-Path -LiteralPath $File).Path
    if ([IO.Path]::GetExtension($entry) -ne '.yns') { throw 'Expected a .yns file' }
    $name = [IO.Path]::GetFileNameWithoutExtension($entry)
    $target = Join-Path (Split-Path -Parent $entry) "build\$name"
    New-Item -ItemType Directory -Force $target | Out-Null
    $stem = "$target\$name.self.$Action"
    $translation = if($Action -in 'testbuild','check') { 'test' } else { $Action }
    Convert-YnsSource $compiler $entry "$stem.cpp" $translation
    if ($Action -eq 'cpp') { Write-Output "$stem.cpp"; return }
    $out = "$stem.exe"
    if ($Action -eq 'build') { $out = "$stem.wasm" }
    # Only reuse a binary whose translation, tools, runtime and binary hash match.
    $cacheable = $Action -in 'native','run','testbuild','test' -and $env:YNS_NO_CACHE -ne '1'
    $hit=$false
    if($cacheable){
        $inputs=@($PSCommandPath,$driver,"$stem.cpp")
        $inputs+=@(Get-ChildItem -Path "$root\src" -Recurse -File -Filter '*.hpp' | Sort-Object FullName | ForEach-Object {$_.FullName})
        $inputs+="$root\src\vendor\httplib.h"
        $key=@($env:YNS_CPU,$env:CL,$env:_CL_,$env:LINK,$env:INCLUDE,$env:LIB,$tools) -join '|'
        foreach($inputFile in $inputs){$key+='|'+(Get-YnsDigest $inputFile)}
        $hash=[Security.Cryptography.SHA256]::Create()
        try{$key=[BitConverter]::ToString($hash.ComputeHash([Text.Encoding]::UTF8.GetBytes($key)))}finally{$hash.Dispose()}
        if((Test-Path -LiteralPath "$out.key") -and (Test-Path -LiteralPath $out)){
            $hit=[IO.File]::ReadAllText("$out.key") -ceq ($key+'|'+(Get-YnsDigest $out))
        }
    }
    if(!$hit){
        Invoke-YnsCompile "$stem.cpp" $out $Action
        if($cacheable){[IO.File]::WriteAllText("$out.key",$key+'|'+(Get-YnsDigest $out))}
    }
    if ($Action -eq 'check') { Write-Output 'OK'; return }
    if ($Action -eq 'test' -or $Action -eq 'run') {
        & $out @ProgramArgs
        if ($LASTEXITCODE) { throw "Program exited with code $LASTEXITCODE" }
        if ($Action -eq 'test') { Write-Output 'Tests passed' }
    } else { Write-Output $out }
} finally {
    foreach ($key in $envCopy.Keys) { [Environment]::SetEnvironmentVariable($key,$envCopy[$key],'Process') }
}
