# Time repeated builds of the complete ledger with and without reuse.
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$work=New-Item -ItemType Directory -Force "$root\build\rebuild-$([guid]::NewGuid().ToString('N'))"
$entry=& "$root\yns.cmd" init "$work" expenses
if($LASTEXITCODE){throw 'Template failed'}
$forced=& "$root\yns.cmd" init "$work\uncached" expenses
if($LASTEXITCODE){throw "Second template failed"}
$old=$env:YNS_NO_CACHE
$samples=[ordered]@{forced=@();cached=@()}
Push-Location $work
try{
    $env:YNS_NO_CACHE='0'
    $binary=& "$root\yns.cmd" build $entry
    if($LASTEXITCODE){throw 'Initial build failed'}
    $stamp=(Get-Item $binary).LastWriteTimeUtc
    for($i=0;$i -lt 3;$i++){
        foreach($key in 'cached','forced'){
            $env:YNS_NO_CACHE=if($key -eq 'forced'){'1'}else{'0'}
            $source=if($key -eq 'forced'){$forced}else{$entry}
            $timer=[Diagnostics.Stopwatch]::StartNew()
            $exe=& "$root\yns.cmd" build $source
            $timer.Stop()
            if($LASTEXITCODE){throw 'Build failed'}
            $new=(Get-Item $exe).LastWriteTimeUtc
            if(($new -eq $stamp) -ne ($key -eq 'cached')){throw "Unexpected reuse $key"}

            if(((& $exe list) -join ' ') -notmatch 'Total in cents: 0' -or $LASTEXITCODE){throw 'Ledger failed'}
            $samples[$key]+=[Math]::Round($timer.Elapsed.TotalMilliseconds,2)
        }
    }
    $medians=[ordered]@{}
    foreach($k in $samples.Keys){$medians[$k]=($samples[$k]|Sort-Object)[1]}
    $result=[ordered]@{medianMs=$medians;samples=$samples}
    $result|ConvertTo-Json -Depth 5|Set-Content "$root/build/rebuild-results.json" -Encoding utf8
    $medians|ConvertTo-Json
}finally{Pop-Location;$env:YNS_NO_CACHE=$old}
