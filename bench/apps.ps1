# Paired checks of edits to the complete application, including test bodies.
param([ValidateRange(3,31)][int]$Rounds=5,[string]$Baseline,[double]$MaxRatio=1.4)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$dir=New-Item -ItemType Directory -Force "$root\build\app-check-$([guid]::NewGuid().ToString('N'))"
$previous=$env:YNS_NO_CACHE
$report=[ordered]@{os=[Environment]::OSVersion.VersionString;cpu=$env:PROCESSOR_IDENTIFIER;rounds=$Rounds;apps=@()}
$regressions=@()
if($Baseline){$old=Get-Content -LiteralPath $Baseline -Raw|ConvertFrom-Json}
try{
    foreach($name in 'service','expenses'){
        $file="$dir\$name.yns"
        $inputText=[IO.File]::ReadAllText("$root\examples\$name.yns")
        $needle=if($name -eq 'service'){'unknown endpoint'}else{'Total in cents:'}
        if(!$inputText.Contains($needle)){throw "Missing edit location $name"}
        $samples=[ordered]@{full=@();pch=@()}
        for($i=0;$i -le $Rounds;$i++){
            [IO.File]::WriteAllText($file,$inputText.Replace($needle,"$needle $i"))
            for($j=0;$j -lt 2;$j++){
                $key=@('full','pch')[($i+$j)%2]
                $env:YNS_NO_CACHE=if($key -eq 'full'){'1'}else{'0'}
                $timer=[Diagnostics.Stopwatch]::StartNew()
                $answer=& "$root\yns.cmd" check $file --full --json
                $timer.Stop()
                if($LASTEXITCODE -or !($answer|ConvertFrom-Json).ok){throw "$name $key $answer"}
                if($i){$samples[$key]+=[Math]::Round($timer.Elapsed.TotalMilliseconds,2)}
            }
        }
        $env:YNS_NO_CACHE='0'
        [IO.File]::WriteAllText($file,$inputText+[char]10+'test "invalid" { let n: u64 = "not a number" assert n == 1 }')
        $bad=& "$root\yns.cmd" check $file --full --json
        if(!$LASTEXITCODE -or ($bad|ConvertFrom-Json).ok -or $bad -notmatch 'error C'){throw "Invalid type missed: $bad"}
        $median=[ordered]@{}
        foreach($k in $samples.Keys){
            $sorted=@($samples[$k]|Sort-Object)
            $median[$k]=($sorted[[int][math]::Floor(($Rounds-1)/2)]+$sorted[[int][math]::Floor($Rounds/2)])/2
        }
        $report.apps+=[ordered]@{app=$name;medianMs=$median;samples=$samples}
        if($Baseline){
            $prior=@($old.apps|Where-Object app -eq $name)
            if($prior.Count -ne 1 -or !$prior[0].medianMs.pch){throw "Missing baseline $name"}
            if($median.pch -gt $MaxRatio*$prior[0].medianMs.pch){$regressions+=$name}
        }
        "$name $($median|ConvertTo-Json -Compress)"
    }
    $report | ConvertTo-Json -Depth 8 | Set-Content "$root\build\apps.json" -Encoding utf8
    if($regressions.Count){throw "Check time regression $regressions"}
}finally{$env:YNS_NO_CACHE=$previous}
