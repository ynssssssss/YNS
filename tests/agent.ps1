# Integration checks for the resident checker and the direct Win64 emitter.
param([switch]$NoMSVC)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$exe="$root\build\ynsc\agent.exe"
$cli="$root\yns.cmd"
$temp="$root\build\agent-test-$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Force $temp | Out-Null
$utf8=[Text.UTF8Encoding]::new($false)
function Save-Fixture($name,$text){ [IO.File]::WriteAllText("$temp\$name.yns",$text,$utf8) }
function Assert-Result($condition,$description){if(!$condition){throw "Check failed $description"}}
function Send-Request($data){
    $server.StandardInput.WriteLine((ConvertTo-Json $data -Depth 8 -Compress))
    $line=$server.StandardOutput.ReadLine()
    if(!$line){throw 'Server closed unexpectedly'}
    ConvertFrom-Json $line
}
function Build-Direct($name){
    $result=& $exe direct "$temp\$name.yns" | ConvertFrom-Json
    if(!$result.ok){throw ($result | ConvertTo-Json -Depth 5)}
    return $result.path
}
$psi=[Diagnostics.ProcessStartInfo]::new()
$psi.FileName=$exe
$psi.Arguments='serve'
$psi.UseShellExecute=$false
$psi.WorkingDirectory=$temp
$psi.RedirectStandardInput=$true
$psi.RedirectStandardOutput=$true
$psi.CreateNoWindow=$true
$server=[Diagnostics.Process]::Start($psi)
try{
    $program=@"
use "dep.yns"
fn step(state: u64) -> u64 { inc(state) }
fn double(n: u64) -> u64 { n * 2 }
fn main() { print(step(40)) }
test "depends" { assert step(40) > 40 }
test "other" { assert double(10) == 20 }
"@
    Save-Fixture main $program
    Save-Fixture dep 'fn inc(n:u64)->u64{n+1}'
    $first=Send-Request @{op='test';file='main.yns';changed=$true;id='first'}
    Assert-Result ($first.ok -and $first.checked.Count -eq 6 -and $first.passed -eq 2 -and $first.id -eq 'first') 'initial check'
    $summary=Send-Request @{op='test';file='main.yns';changed=$true;compact=$true;id=37}
    Assert-Result ($summary.ok -and $summary.id -eq 37 -and $summary.checked_count -eq 0 -and $summary.skipped -eq 2 -and !$summary.results -and !$summary.engine) 'compact baseline'
    $rev=$summary.revision
    $patch=@{file='dep.yns';from='n+1';to='n'}
    $failure=Send-Request @{op='preview';revision=$rev;patch=$patch;compact=$true}
    Assert-Result ($failure.failed -eq 1 -and $failure.results[0].diagnostic.code -eq 'assertion_failed' -and $failure.checked_count -eq 1 -and $failure.skipped -eq 1) 'compact failure details'
    foreach($from in 'fn','absent',''){
        $no=Send-Request @{op='reload';revision=$rev;patch=@{from=$from;to='x'};compact=$true}
        Assert-Result (!$no.ok -and $no.revision -eq $rev) 'reject ambiguous and missing patches'
    }
    $stale=Send-Request @{op='reload';revision=0;patch=$patch}
    Assert-Result (!$stale.ok -and $stale.revision -eq $rev) 'stale patch'
    $missing=Send-Request @{op='reload';patch=$patch}
    Assert-Result (!$missing.ok -and $missing.revision -eq $rev) 'missing patch revision'
    $overlay=Send-Request @{op='reload';file='main.yns';overlays=@{'dep.yns'='fn inc(n:u64)->u64{n+8}'}}
    $accepted=Send-Request @{op='reload';revision=$overlay.revision;patch=@{file='dep.yns';from='n+8';to='n+2'};compact=$true}
    $run=Send-Request @{op='run';compact=$true}
    Assert-Result ($accepted.ok -and $accepted.checked_count -eq 1 -and $run.stdout.Trim() -eq '42' -and (Get-Content "$temp/dep.yns" -Raw).Contains('n+1')) 'patch uses overlay and leaves disk untouched'
    $restore=Send-Request @{op='test';file='main.yns'}
    Assert-Result $restore.ok 'restore baseline'
    $first.revision=$restore.revision
    $info=Send-Request @{op='context';name='inc'}
    Assert-Result ($info.symbol.params[0].type -eq 'u64' -and $info.symbol.callers[0] -eq 'step' -and $info.symbol.tests.Count -eq 1 -and $info.symbol.tests[0] -eq 'depends') 'imported function context'
    $probe=Send-Request @{op='preview';file='main.yns';revision=$first.revision;overlays=@{'dep.yns'='fn inc(n:u64)->u64{n}'}}
    Assert-Result ($probe.preview -and $probe.failed -eq 1 -and $probe.skipped -eq 1 -and $probe.revision -eq $first.revision) 'preview failing candidate'
    $probe=Send-Request @{op='preview';file='main.yns';overlays=@{'dep.yns'='fn inc(n:u64)->u64{n+5}'}}
    Assert-Result ($probe.ok -and $probe.passed -eq 1 -and $probe.skipped -eq 1) 'preview passing candidate'
    $probe=Send-Request @{op='preview';file='main.yns';source='fn incomplete('}
    Assert-Result (!$probe.ok -and $probe.revision -eq $first.revision) 'invalid preview'
    $candidate='test "probe" (seed:u64){assert seed<9}'
    $trial=Send-Request @{op='preview';file='main.yns';source=$candidate}
    $again=$trial.results[0].replay
    Assert-Result ($again.op -eq 'preview' -and $again.seed -eq 9) 'candidate replay options'
    $again | Add-Member -NotePropertyMembers @{file='main.yns';source=$candidate}
    $retry=Send-Request $again
    Assert-Result ($retry.preview -and $retry.failed -eq 1 -and $retry.results[0].original_seed -eq 9) 'candidate replay'
    $verify=Send-Request @{op='test';changed=$true;revision=$first.revision}
    Assert-Result ($verify.ok -and $verify.skipped -eq 2) 'preview leaves cache intact'
    $tick=Send-Request @{op='tick'}
    Assert-Result ($tick.state -eq 1) 'first tick'
    $trivia=Send-Request @{op='test';file='main.yns';source=('  '+$program);changed=$true}
    Assert-Result ($trivia.reused -eq 6 -and $trivia.skipped -eq 2) 'trivia reuses checks and tests'
    $edit=Send-Request @{op='test';file='main.yns';changed=$true;overlays=@{'dep.yns'='fn inc(n:u64)->u64{n+3}'}}
    Assert-Result ($edit.checked.Count -eq 1 -and $edit.checked[0] -eq 'inc' -and $edit.reused -eq 5 -and $edit.passed -eq 1 -and $edit.results[0].name -eq 'depends') 'selective test rerun'
    $next=Send-Request @{op='tick'}
    Assert-Result ($next.state -eq 4) 'reload preserves state'
    $bad=Send-Request @{op='reload';file='main.yns';overlays=@{'dep.yns'='fn inc(n:u64)->bool{n==0}'}}
    Assert-Result (!$bad.ok -and $bad.diagnostic.code -eq 'type_mismatch' -and $bad.revision -eq $edit.revision) 'caller rechecked on signature edit'
    $next=Send-Request @{op='tick'}
    Assert-Result ($next.state -eq 7) 'failed update preserved program'
    $stale=Send-Request @{op='tick';revision=1}
    Assert-Result (!$stale.ok) 'stale edit rejected'
    $fix=Send-Request @{op='check';file='main.yns';source=$program.Replace('inc(state)','inc(stat)')}
    Assert-Result ($fix.diagnostic.edit.replacement -eq 'state' -and $fix.diagnostic.line -eq 2) 'structured edit'
    $deleted=Send-Request @{op='check';file='main.yns';overlays=@{'dep.yns'=''}}
    Assert-Result ($deleted.diagnostic.code -eq 'unbound_name') 'deleted callee'
    $prop=Send-Request @{op='test';file='main.yns';source='test "size" (seed:u64){assert seed<9}'}
    Assert-Result ($prop.failed -eq 1 -and $prop.results[0].original_seed -eq 101 -and $prop.results[0].seed -eq 9) 'shrinking'
    $again=Send-Request $prop.results[0].replay
    Assert-Result ($again.failed -eq 1 -and $again.results[0].original_seed -eq 9) 'replay'
    $cycle=Send-Request @{op='check';file='main.yns';source='use "main.yns"'}
    Assert-Result ($cycle.diagnostic.code -eq 'import_cycle') 'cyclic imports'
    $unsupported=Send-Request @{op='check';file='main.yns';source='fn main(){let list=[1,2]}'}
    Assert-Result ($unsupported.diagnostic.code -eq 'full_check_required') 'unsupported code explicitly rejected'
    'Incremental checking, transitive impact, reload, replay and diagnostics passed'
    $r=& $cli test "$temp\main.yns" --changed --json | ConvertFrom-Json
    Assert-Result ($r.passed -eq 2) 'first disk cache'
    $r=& $cli test "$temp\main.yns" --changed --json | ConvertFrom-Json
    Assert-Result ($r.skipped -eq 2) 'disk reuse'
    Save-Fixture dep 'fn inc(n:u64)->u64{n}'
    for($i=0;$i -lt 2;$i++){
        $r=& $cli test "$temp\main.yns" --changed --json | ConvertFrom-Json
        Assert-Result ($r.failed -eq 1 -and $r.skipped -eq 1) 'failure never cached'
    }
    'Cross-process test selection passed'
    $source=@"
fn fib(n:u64)->u64{if n<2 {n} else {fib(n-1)+fib(n-2)}}
fn sub(x:u64,y:u64)->u64{x-y}
fn main(){
    let total=0
    for i in 0..12 { if i==3 {continue} if i==10 {break} total=total+i }
    while total<45 { total=total+1 }
    print(total)
    print(fib(16))
    print(sub(50,8))
    print(0-1)
    print(18446744073709551615 / 5)
    print(40%7)
    print(!false)
    print(2>8)
    print("hello")
    assert "abc"!="acb"
    assert "abc"!="abcd"
    assert "same"=="same"
}
"@
    Save-Fixture calc $source
    $vm=Send-Request @{op='run';file='calc.yns'}
    $binary=Build-Direct calc
    $answer=(& $binary) -join '|'
    Assert-Result ($LASTEXITCODE -eq 0 -and $answer -eq '45|987|42|18446744073709551615|3689348814741910323|5|true|false|hello') 'native answers'
    Assert-Result ($vm.ok -and ($vm.stdout.Trim() -split '\r?\n' -join '|') -eq $answer) 'interpreter equivalence'
    if(!$NoMSVC){
        $ref=(& $cli run "$temp\calc.yns") -join '|'
        Assert-Result ($ref -eq $answer) 'MSVC equivalence'
    }
    Save-Fixture zero 'fn main(){print(1/0)}'
    $binary=Build-Direct zero
    & $binary
    Assert-Result ($LASTEXITCODE -eq 1) 'division by zero'
    Save-Fixture input 'fn main(){print(parse_u64(read_all(32).trim()))}'
    $binary=Build-Direct input
    foreach($n in '0','1','42','18446744073709551615'){
        $value=" $n " | & $binary
        Assert-Result ($LASTEXITCODE -eq 0 -and $value -eq $n) "decimal $n"
    }
    foreach($n in '','-1','1 2','18446744073709551616','123456789012345678901234567890123'){
        $n | & $binary | Out-Null
        Assert-Result ($LASTEXITCODE -eq 1) "invalid decimal $n"
    }
    'Direct x64, loops, recursion, overflow, input and error handling passed'
}finally{
    $server.StandardInput.Close()
    if(!$server.WaitForExit(5000)){$server.Kill()}
    $server.Dispose()
}
