param([switch]$SkipDesktop)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$cli="$root\yns.cmd"
$work=New-Item -ItemType Directory -Force "$root\build\apps-$([guid]::NewGuid().ToString('N'))"
function Confirm-Yns($ok,$what){ if(!$ok){throw "Failed $what"} }
Push-Location $work
try {
    $events=@(
        @{op='test';file="$root\examples\live.yns"}
        @{op='tick'}
        @{op='apply';revision=1;patch=@{from='n + 1';to='n + 0'}}
        @{op='apply';revision=1;patch=@{from='assert square(6) == 36';to='assert true'}}
        @{op='apply';revision=1;patch=@{from='delta(state)';to='delat(state)'};repair=$true}
        @{op='apply';revision=2;patch=@{from='n + 1';to='n + 3'};compact=$true}
        @{op='tick'}
        @{op='reset'}
        @{op='test';file="$root\examples\live.yns"}
        @{op='apply';revision=1;patch=@{from='n + 1';to='n + 5'}}
    ) | ForEach-Object {$_|ConvertTo-Json -Compress} | & $cli serve | ForEach-Object {$_|ConvertFrom-Json}
    Confirm-Yns ($events[0].passed -eq 2 -and $events[1].state -eq 1) 'baseline'
    Confirm-Yns ($events[2].failed -eq 1 -and !$events[2].applied -and $events[2].revision -eq 1) 'rollback'
    Confirm-Yns ($events[3].diagnostic.message -match 'baseline tests') 'guard test changes'
    Confirm-Yns ($events[4].repair.replacement -eq 'delta' -and $events[4].applied -and $events[4].passed -eq 2) 'repair'
    Confirm-Yns ($events[5].applied -and $events[5].passed -eq 1 -and $events[6].state -eq 4) 'stateful apply'
    Confirm-Yns ($events[9].diagnostic.message -eq 'Stale revision') 'guard reset'
    'Apply, rollback, repair and state passed'
    $entry=& $cli init ledger expenses
    Confirm-Yns ($LASTEXITCODE -eq 0) 'init'
    $test=& $cli verify $entry --json | ConvertFrom-Json
    Confirm-Yns ($test.ok -and $test.passed -eq 1) 'ledger tests'
    $exe=$test.path
    Confirm-Yns ((Test-Path $exe) -and $test.results.Count -eq 0) 'verified binary'
    & $exe add Food 1250 | Out-Null
    $summary=(& $exe add Food 100) -join ' '
    Confirm-Yns ($summary -match 'Total in cents: 1350' -and $summary -match 'Food   1350 ct') 'persisted sum'
    & $exe export | Out-Null
    $csv=[IO.File]::ReadAllText("$work\expenses.csv")
    Confirm-Yns ($csv.Replace([string][char]13,'') -eq "category,cents`nFood,1250`nFood,100`n") 'CSV'
    $listener=[Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback,0)
    $listener.Start()
    $port=$listener.LocalEndpoint.Port
    $listener.Stop()
    $server=Start-Process -FilePath $exe -ArgumentList "serve $port 2" -WorkingDirectory $work -WindowStyle Hidden -PassThru
    try{
        $data=$null
        for($i=0;$i -lt 20;$i++){
            try{$data=Invoke-RestMethod "http://127.0.0.1:$port/summary" -TimeoutSec 2;break}
            catch{Start-Sleep -Milliseconds 100}
        }
        Confirm-Yns ($data -match '1350') 'HTTP summary'
        Confirm-Yns ((Invoke-RestMethod "http://127.0.0.1:$port/expenses.csv" -TimeoutSec 3) -eq $csv) 'HTTP CSV'
        Confirm-Yns ($server.WaitForExit(5000)) 'server shutdown'
    }finally{if(!$server.HasExited){$server.Kill()};$server.Dispose()}
    'Ledger CLI, database, CSV and HTTP passed'
    if(!$SkipDesktop){
        $window=Start-Process -FilePath $exe -WorkingDirectory $work -WindowStyle Minimized -PassThru
        try{
            for($i=0;$i -lt 50;$i++){
                $window.Refresh()
                if($window.MainWindowTitle -match 'Ledger'){break}
                Start-Sleep -Milliseconds 100
            }
            Confirm-Yns ($window.MainWindowTitle -match 'Ledger') 'native window'
            & "$PSScriptRoot/form.ps1" -Window $window -Workspace $work.FullName
            Confirm-Yns ($window.CloseMainWindow() -and $window.WaitForExit(5000)) 'window close'
            'Desktop launch and close passed'
        }finally{if(!$window.HasExited){$window.Kill()};$window.Dispose()}
    }
}finally{Pop-Location}
