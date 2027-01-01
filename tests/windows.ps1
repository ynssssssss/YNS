param([switch]$Quick)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$cli=Join-Path $root 'yns.cmd'
$cases=if($Quick){'vectors'}else{'vectors','hello','events','agent','csv','channel','count','data','echo','jobs','language','matrix','memory','service','tasks','users','fixtures','budget','expenses','contracts','schedules','contacts','routes','gateway'}
foreach($name in $cases) {
    $response=& $cli test "$root\examples\$name.yns" --json
    if($LASTEXITCODE){ throw "$name $response" }
    $report=$response | ConvertFrom-Json
    if(!$report.ok -or $report.passed -lt 1){throw "No passing tests for $name"}
    "$name passed $($report.passed)"
}
$work=Join-Path $root ('build\project-'+[guid]::NewGuid().ToString('N'))
& $cli init $work | Out-Null
if($LASTEXITCODE){throw 'init failed'}
Push-Location $work
try {
    $utf8=[Text.UTF8Encoding]::new($false)
    [IO.File]::WriteAllText("$work\value.yns",'fn value() -> u64 { 42 }',$utf8)
    [IO.File]::WriteAllText("$work\lib.yns",'use "value.yns" fn number() -> u64 { value() }',$utf8)
    & $cli add example lib.yns | Out-Null
    if($LASTEXITCODE){throw 'add failed'}
    $source=@"
use "@example"
fn main() { print(number()) }
test "positive" { assert number() == 42 }
test "negative" { assert false }
test "property" (seed: u64) { assert seed != 7 }
"@
    [IO.File]::WriteAllText("$work\main.yns",$source,$utf8)
    $output=& $cli run --json | ConvertFrom-Json
    if (!$output.ok -or $output.stdout.Trim() -ne '42'){throw 'package import failed'}
    $bad=& $cli test --json | ConvertFrom-Json
    if ($LASTEXITCODE -ne 1 -or $bad.failed -ne 2 -or $bad.passed -ne 1){throw 'isolation failed'}
    $replay=& $cli test --filter=property --seed=7 --json | ConvertFrom-Json
    if ($LASTEXITCODE -ne 1 -or $replay.failed -ne 1 -or $replay.skipped -ne 2){throw 'replay failed'}
    [IO.File]::WriteAllText("$work\value.yns",'fn value() -> u64 { 8 }',$utf8)
    $changed=& $cli check --json | ConvertFrom-Json
    if ($LASTEXITCODE -ne 1 -or $changed.message -notmatch 'Dependency example changed'){throw 'lock bypassed'}
    & $cli lock | Out-Null
    if($LASTEXITCODE){throw 'lock failed'}
    'Package integrity, isolation and replay passed'
} finally { Pop-Location }
