param([switch]$SkipDesktop)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$work=New-Item -ItemType Directory -Force "$root/build/workspace-$([guid]::NewGuid().ToString('N'))"
$cli="$root\yns.cmd"
function Assert-Yns31($condition,[string]$message){
    if(!$condition){throw $message}
}
function Write-Fixture31($file,$body){
    [IO.File]::WriteAllText("$work\$file",$body,[Text.UTF8Encoding]::new($false))
}
function Test-Rejected31($code,$pattern){
    Write-Fixture31 invalid.yns $code
    $message=& $cli check invalid.yns --full --json 2>&1
    Assert-Yns31 ($LASTEXITCODE -ne 0 -and ($message -join ' ') -match $pattern) "Expected $pattern, got $message"
}
function Send-Yns31($request){
    $process.StandardInput.WriteLine(($request|ConvertTo-Json -Compress -Depth 12))
    $reply=$process.StandardOutput.ReadLine()
    if(!$reply){throw 'Session stopped'}
    $reply|ConvertFrom-Json
}
Push-Location $work
try {
    Write-Fixture31 a.yns 'fn inc(n:u64)->u64{n+1} // inc(0)'
    Write-Fixture31 b.yns 'fn cost(n:u64)->u64{n*2}'
    Write-Fixture31 main.yns @"
use "a.yns"
use "b.yns"
fn step(state:u64)->u64 { inc(state) }
fn main(){print(cost(step(2)))}
test "add" {assert step(1)>1}
test "cost" {assert cost(2)>2}
"@
    $psi=[Diagnostics.ProcessStartInfo]::new("$root\build\ynsc\agent.exe",'serve')
    $psi.WorkingDirectory=$work.FullName
    $psi.UseShellExecute=$false
    $psi.RedirectStandardInput=$true
    $psi.RedirectStandardOutput=$true
    $process=[Diagnostics.Process]::Start($psi)
    try{
        $base=Send-Yns31 @{op='test';file='main.yns'}
        Assert-Yns31 ($base.passed -eq 2) 'Initial tests'
        $a=@{file='a.yns';from='n+1';to='n+3'}
        $b=@{file='b.yns';from='n*2';to='n*4'}
        $failure=Send-Yns31 @{op='apply';revision=1;patch=@($a,@{file='b.yns';from='n*2';to='n*0'})}
        Assert-Yns31 (!$failure.ok -and $failure.revision -eq 1 -and (Send-Yns31 @{op='run'}).stdout.Trim() -eq '6') 'Atomic rollback'
        $response=Send-Yns31 @{op='preview';revision=1;patch=@($a,$b)}
        Assert-Yns31 ($response.ok -and $response.passed -eq 2 -and $response.checked.Count -eq 2) 'Atomic preview'
        foreach($name in 'first','second','competing'){
            $patch=if($name -eq 'second'){$b}else{$a}
            $result=Send-Yns31 @{op='plan';plan=$name;revision=1;patch=$patch}
            Assert-Yns31 ($result.plan -eq $name) "Plan $name"
        }
        $one=Send-Yns31 @{op='merge';plan='first';revision=1}
        $two=Send-Yns31 @{op='merge';plan='second';revision=2}
        $blocked=Send-Yns31 @{op='merge';plan='competing';revision=3}
        Assert-Yns31 ($one.applied -and $two.applied -and $blocked.diagnostic.message -match 'conflict') 'Independent merges'
        $rename=Send-Yns31 @{op='rename';name='inc';to='advance';commit=$true;revision=3}
        Assert-Yns31 ($rename.applied -and $rename.edits.Count -eq 2 -and $rename.passed -eq 2) 'Cross-file rename'
        $collision=Send-Yns31 @{op='rename';name='advance';to='cost';revision=4}
        Assert-Yns31 (!$collision.ok) 'Collision'
        $record=Send-Yns31 @{op='record';name='advance';input=41}
        Assert-Yns31 ($record.observed -eq 44 -and $record.test.Contains('advance(41) == 44')) 'Test generation'
        $null=Send-Yns31 @{op='tick'}
        $saved=Send-Yns31 @{op='checkpoint';revision=4}
        $null=Send-Yns31 @{op='reset'}
        $restored=Send-Yns31 @{op='restore';snapshot=$saved.snapshot}
        Assert-Yns31 ($restored.passed -eq 2 -and (Send-Yns31 @{op='tick'}).state -eq 6) 'Checkpoint restore'
        $check=Send-Yns31 @{op='preview';revision=$restored.revision;patch=@{from='fn main()';to=($record.test+' fn main()')}}
        Assert-Yns31 ($check.ok -and $check.passed -eq 1) 'Generated test executes'
        $lookup=@{op='search';file='main.yns';query='inc';max_bytes=200}
        $first=Send-Yns31 $lookup
        $second=Send-Yns31 $lookup
        Assert-Yns31 ($first.indexed -eq 3 -and $second.indexed -eq 0 -and $second.bytes -le 200 -and $first.items[0].file -eq 'a.yns') 'Budgeted search'
        $null=Send-Yns31 @{op='test';file='main.yns'}
        Write-Fixture31 a.yns 'fn inc(n:u64)->u64{cost(n)}'
        $changed=Send-Yns31 @{op='test';file='main.yns';changed=$true}
        Assert-Yns31 ($changed.passed -eq 1 -and (Send-Yns31 $lookup).indexed -eq 1) 'Dependency edit'
        Write-Fixture31 b.yns 'fn cost(n:u64)->u64{n*3}'
        $changed=Send-Yns31 @{op='test';file='main.yns';changed=$true}
        Assert-Yns31 ($changed.passed -eq 2 -and $changed.checked.Count -eq 1) 'Reverse dependencies'
        Write-Fixture31 b.yns 'fn cost(n:bool)->u64{2}'
        $invalid=Send-Yns31 @{op='check';file='main.yns'}
        Assert-Yns31 (!$invalid.ok -and (Send-Yns31 @{op='run'}).stdout.Trim() -eq '18') 'Signature rollback'
        'Workspace tests passed'
    } finally {
        $process.StandardInput.Close()
        if(!$process.WaitForExit(3000)){$process.Kill()}
        $process.Dispose()
    }
    Write-Fixture31 short.yns 'fn main(){let zero = 0 print(true || 1 / zero > 0) print(false && 1 / zero > 0) print(false || true && false)}'
    $direct=& $cli direct short.yns | ConvertFrom-Json
    Assert-Yns31 ($direct.ok -and ((& $direct.path) -join ',') -eq 'true,false,false') 'Native short circuit'
    $answers=@('{"op":"run","file":"short.yns"}','{"op":"check","file":"short.yns","source":"fn main(){print(true && 1)}"}') | & $cli serve | ForEach-Object {$_|ConvertFrom-Json}
    Assert-Yns31 ($answers[0].stdout.Trim().Replace([char]10,[char]44) -eq 'true,false,false' -and $answers[1].diagnostic.code -eq 'type_mismatch') 'Interpreted short circuit'
    Test-Rejected31 'fn clock()->u64{now_ms()} fn main() needs { Stdio } {print(clock())}' 'needs Clock'
    Test-Rejected31 'refine Port = 1..65536 fn main(){print(Port.literal(65536).number())}' 'Literal outside refinement'
    Test-Rejected31 'fn main(){let xs=[1,2] for item in xs {xs.push(item)}}' 'mutation during iteration'
    Test-Rejected31 'fn main(){let x=42 let y=move x print(x)}' 'consumed'
    'Negative compiler tests passed'
    $search=& $cli pkg search multiply --json | ConvertFrom-Json
    Assert-Yns31 ($search.packages.Count -eq 1 -and $search.packages[0].name -eq 'matrix') 'Registry search'
    & $cli init deps | Out-Null
    Push-Location deps
    try{
        & $cli add csv '@csv' | Out-Null
        Assert-Yns31 ($LASTEXITCODE -eq 0) 'Bundled dependency'
        Write-Fixture31 deps/main.yns 'use "@csv" fn main(){print(csv_parse("a,b").unwrap_or([]).len())}'
        $answer=& $cli run --json|ConvertFrom-Json
        Assert-Yns31 ($answer.ok -and $answer.stdout.Trim() -eq '1') 'Locked import'
    }finally{Pop-Location}
    $entry=& $cli init contacts contacts
    $app=& $cli verify $entry --json|ConvertFrom-Json
    Assert-Yns31 ($app.ok -and $app.passed -eq 1) 'Contact template'
    if(!$SkipDesktop){
        $window=Start-Process -FilePath $app.path -WorkingDirectory $work.FullName -WindowStyle Minimized -PassThru
        try{
            for($i=0;$i -lt 50;$i++){
                $window.Refresh()
                if($window.MainWindowTitle -match 'YNS Contacts'){break}
                Start-Sleep -Milliseconds 100
            }
            & "$PSScriptRoot/form.ps1" -Window $window -Workspace $work.FullName -Contacts
        }finally{
            if(!$window.HasExited){$null=$window.CloseMainWindow();if(!$window.WaitForExit(3000)){$window.Kill()}}
            $window.Dispose()
        }
    }
}finally{Pop-Location}
