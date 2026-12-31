# Record a repeatable agent session without exposing local paths or clock jitter.
param([string]$Output)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$psi=[Diagnostics.ProcessStartInfo]::new()
$psi.FileName="$root\build\ynsc\agent.exe"
$psi.Arguments='serve'
$psi.WorkingDirectory=$root
$psi.UseShellExecute=$false
$psi.CreateNoWindow=$true
$psi.RedirectStandardInput=$true
$psi.RedirectStandardOutput=$true
$child=[Diagnostics.Process]::Start($psi)
$file='examples/live.yns'
$source=[IO.File]::ReadAllText("$root\$file").Replace([string][char]13,'')
$changed=$source.Replace('n + 1','n + 3')
$events=[Collections.Generic.List[object]]::new()
function Invoke-Step([string]$label,$request){
    $child.StandardInput.WriteLine((ConvertTo-Json -InputObject $request -Depth 6 -Compress))
    $line=$child.StandardOutput.ReadLine()
    if(!$line){throw "Missing reply for $label"}
    $reply=$line | ConvertFrom-Json
    $reply.PSObject.Properties.Remove('elapsed_us')
    if($reply.diagnostic){$reply.diagnostic.file=$file}
    foreach($r in $reply.results){if($r.diagnostic){$r.diagnostic.file=$file}}
    $events.Add([ordered]@{step=$label;request=$request;reply=$reply})
    return $reply
}
function Confirm-Result($ok,$expected){ if(!$ok){throw "Failed to verify $expected"} }
try {
    $start=Invoke-Step 'Load and test' ([ordered]@{op='test';file=$file;source=$source;changed=$true})
    Confirm-Result ($start.checked.Count -eq 6 -and $start.passed -eq 2) 'initial suite'
    $tick=Invoke-Step 'Advance' ([ordered]@{op='tick'})
    Confirm-Result ($tick.state -eq 1) 'state 1'
    $edit=Invoke-Step 'Change one body' ([ordered]@{op='test';file=$file;source=$changed;changed=$true})
    Confirm-Result ($edit.reused -eq 5 -and $edit.checked[0] -eq 'delta' -and $edit.passed -eq 1 -and $edit.skipped -eq 1 -and $edit.results[0].name -eq 'step increases') 'transitive impact'
    $bad=$changed.Replace('delta(state)','delat(state)')
    $errorReply=Invoke-Step 'Reject typo' ([ordered]@{op='reload';file=$file;source=$bad})
    $fix=$errorReply.diagnostic.edit
    Confirm-Result (!$errorReply.ok -and $fix.expected -eq 'delat' -and $fix.replacement -eq 'delta') 'diagnostic edit'
    $next=Invoke-Step 'Run last valid version' ([ordered]@{op='tick'})
    Confirm-Result ($next.state -eq 4 -and $next.revision -eq $edit.revision) 'transactional update'
    $lines=$bad.Split([char]10)
    $row=$lines[$fix.line-1]
    $offset=$fix.column-1
    Confirm-Result ($row.Substring($offset,$fix.expected.Length) -ceq $fix.expected) 'old token'
    $lines[$fix.line-1]=$row.Remove($offset,$fix.expected.Length).Insert($offset,$fix.replacement)
    $new=$lines -join [char]10
    Confirm-Result ($new -ceq $changed) 'corrected source'
    $repaired=Invoke-Step 'Apply and verify edit' ([ordered]@{op='reload';file=$file;source=$new;revision=$next.revision})
    Confirm-Result $repaired.ok 'repaired program'
    $failure=Invoke-Step 'Find a counterexample' ([ordered]@{op='test';file=$file;source='test "size" (seed:u64){assert seed<9}'})
    $case=$failure.results[0]
    Confirm-Result ($case.original_seed -eq 101 -and $case.seed -eq 9) 'counterexample reduction'
    $again=Invoke-Step 'Replay smallest seed' $case.replay
    Confirm-Result (!$again.ok -and $again.results[0].original_seed -eq 9) 'replay'
    $log=ConvertTo-Json -InputObject $events.ToArray() -Depth 12
    if($Output){[IO.File]::WriteAllText([IO.Path]::GetFullPath($Output),$log,[Text.UTF8Encoding]::new($false))}
    else{$log}
} finally {
    $child.StandardInput.Close()
    if(!$child.WaitForExit(5000)){$child.Kill()}
    $child.Dispose()
}
