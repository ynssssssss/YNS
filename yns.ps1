# Main Windows CLI for the self-hosted frontend.
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
$cli="$root\ynsc.ps1"
$compiler="$root\build\ynsc\ynsc.exe"
$utf8=[Text.UTF8Encoding]::new($false)
[Console]::OutputEncoding=$utf8
$version='3.1.0-preview.1'
$positional=@()
$programArgs=@()
$json=$false
$after=$false
$filter=''
$seed=$null
foreach ($arg in $args) {
    if ($after) { $programArgs+=$arg }
    elseif ($arg -eq '--') { $after=$true }
    elseif ($arg -eq '--changed') { continue }
    elseif ($arg -eq '--full') { continue }
    elseif ($arg -eq '--json') { $json=$true }
    elseif ($arg -like '--filter=*') { $filter=$arg.Substring(9) }
    elseif ($arg -like '--seed=*') { $seed=$arg.Substring(7) }
    else { $positional+=$arg }
}
$action=$positional[0]
$file=$positional[1]
function Send-YnsResult($data,[string]$human) {
    if ($json) { ConvertTo-Json -Depth 12 -Compress -InputObject $data }
    elseif ($human) { $human }
    else { ConvertTo-Json -Depth 12 -InputObject $data }
}
function Resolve-YnsFile([string]$dir,[string]$name) {
    [IO.Path]::GetFullPath([IO.Path]::Combine($dir,$name))
}
function Get-YnsRelative([string]$dir,[string]$name) {
    $base=[uri]($dir.TrimEnd('\')+'\')
    [uri]::UnescapeDataString($base.MakeRelativeUri([uri]$name).ToString())
}
function Read-YnsJson([string]$path) { ConvertFrom-Json -InputObject ([IO.File]::ReadAllText($path)) }
function Save-YnsJson([string]$path,$data) {
    [IO.File]::WriteAllText($path,(ConvertTo-Json -Depth 12 -InputObject $data)+"`n",$utf8)
}
function Get-YnsDigestText([string]$path) {
    # Match the reference lock's UTF-8 stream of [relative path, source] pairs.
    $sources=@(& $compiler $path deps)
    if ($LASTEXITCODE -or !$sources.Count) { throw "Unable to enumerate $path" }
    $dir=[IO.Path]::GetDirectoryName($path)
    $seen=@{}
    $sha=[Security.Cryptography.SHA256]::Create()
    try {
        foreach ($source in $sources) {
            $full=[IO.Path]::GetFullPath($source)
            if ($seen.ContainsKey($full)) { continue }
            $seen[$full]=$true
            $relative=Get-YnsRelative $dir $full
            $text=$utf8.GetString([IO.File]::ReadAllBytes($full))
            $items=foreach ($value in @($relative,$text)) {
                $raw=$value.Replace('\','\\').Replace('"','\"').Replace([string][char]13,'\r').Replace([string][char]10,'\n').Replace([string][char]9,'\t').Replace([string][char]8,'\b').Replace([string][char]12,'\f')
                if ($raw -match '[\x00-\x1f]') { throw 'Unsupported source control byte' }
                '"'+$raw+'"'
            }
            $data=$utf8.GetBytes('['+($items -join ',')+']')
            [void]$sha.TransformBlock($data,0,$data.Length,$data,0)
        }
        [void]$sha.TransformFinalBlock([byte[]]::new(0),0,0)
        [BitConverter]::ToString($sha.Hash).Replace('-','').ToLowerInvariant()
    } finally { $sha.Dispose() }
}
function Start-YnsTests([string]$exe) {
    $names=@(& $exe --list)
    if ($LASTEXITCODE) { throw 'Cannot list tests' }
    $results=@()
    $passed=0
    $failed=0
    for($i=0;$i -lt $names.Count;$i++){
        $property=$names[$i].StartsWith('property ')
        $title=$names[$i].Substring($names[$i].IndexOf(' ')+1)
        if (!$title.Contains($filter) -or ($null -ne $seed -and !$property)) { continue }
        $psi=[Diagnostics.ProcessStartInfo]::new()
        $psi.FileName=$exe
        $psi.Arguments=[string]$i
        if ($null -ne $seed) { $psi.Arguments+=' '+$seed }
        $psi.UseShellExecute=$false
        $psi.RedirectStandardOutput=$true
        $psi.RedirectStandardError=$true
        $p=[Diagnostics.Process]::Start($psi)
        try {
            $out=$p.StandardOutput.ReadToEndAsync()
            $err=$p.StandardError.ReadToEndAsync()
            $timeout=!$p.WaitForExit(60000)
            if ($timeout) { $p.Kill(); $p.WaitForExit() }
            $ok=!$timeout -and $p.ExitCode -eq 0
            $item=[ordered]@{name=$title;ok=$ok}
            if ($out.Result) { $item.stdout=$out.Result }
            if ($ok) { $passed++ } else {
                $failed++
                $item.message=if($timeout){'timeout'}else{$err.Result.Trim()}
                if (!$json) { [Console]::Error.WriteLine($title+' '+$item.message) }
            }
            $results+=$item
        } finally { $p.Dispose() }
    }
    if (!$results.Count -and ($filter -or $null -ne $seed)) { throw 'No matching tests' }
    $report=[ordered]@{ok=($failed -eq 0);passed=$passed;failed=$failed;skipped=($names.Count-$results.Count);results=$results}
    if ($action -eq 'verify') {
        if (!$results.Count) { throw 'Verify requires at least one test' }
        $report.results=@($results | Where-Object { !$_.ok })
        if (!$failed) {
            $report.path=& $cli native $file
            Send-YnsResult $report "$passed passed. Built $($report.path)"
            return
        }
    }
    Send-YnsResult $report "$passed passed, $failed failed, $($report.skipped) skipped"
    if ($failed) { exit 1 }
}
try {
    $cwd=$PWD.Path
    if (!$action -or $action -eq '--help') {
        Send-YnsResult @{ok=$true} 'yns serve|direct|catalog [QUERY]|pkg search QUERY|pkg info NAME|search FILE QUERY|init [DIR] [expenses|service|budget|contacts]|new|bootstrap|wasm|skill|check|test|verify|run|native|build|cpp|outline|guide|packages|add|lock|remove [file] [--json] [--changed] [--filter=TEXT] [--seed=N] [-- arguments]'
        return
    }
    if ($action -eq '--version') { Send-YnsResult @{ok=$true;version=$version;edition=1} "YNS $version"; return }
    if ($action -eq 'pkg') {
        if ($file -notin 'search','info' -or $positional.Count -gt 3) { throw 'Expected pkg search TERM or pkg info NAME' }
        $query=[string]$positional[2]
        $items=@(Read-YnsJson "$root\lib\registry.json" | ForEach-Object { $_ } | Where-Object {
            if ($file -eq 'info') { $_.name -ceq $query }
            else { ($_.name+' '+$_.summary+' '+($_.exports -join ' ')).IndexOf($query,[StringComparison]::OrdinalIgnoreCase) -ge 0 }
        })
        if($file -eq 'info' -and !$items.Count){throw 'Unknown bundled package'}
        Send-YnsResult @{ok=$true;packages=$items} ''
        return
    }
    if ($action -eq 'skill') { Send-YnsResult @{ok=$true;message=[IO.File]::ReadAllText("$root\skills\yns\SKILL.md")} ([IO.File]::ReadAllText("$root\skills\yns\SKILL.md")); return }
    if ($action -eq 'guide') { $text=[IO.File]::ReadAllText("$root\GUIDE.md"); Send-YnsResult @{ok=$true;message=$text} $text; return }
    if ($action -eq 'init' -or $action -eq 'new') {
        $template='hello'
        if ($action -eq 'init') {
            if ($positional.Count -gt 3) { throw 'Expected init DIR [expenses|service|budget|contacts]' }
            if ($positional.Count -eq 3) {
                $template=$positional[2]
                if ($template -notin 'hello','expenses','budget','service','contacts') { throw 'Unknown template' }
            }
            $dir=$cwd
            if ($file) { $dir=Resolve-YnsFile $cwd $file }
            [void][IO.Directory]::CreateDirectory($dir)
            foreach ($target in 'yns.json','yns.lock','main.yns') {
                if (Test-Path -LiteralPath "$dir\$target") { throw "Already exists $dir\$target" }
            }
            Save-YnsJson "$dir\yns.json" @{name=[IO.Path]::GetFileName($dir);version='0.1.0';edition='1';entry='main.yns';dependencies=@{}}
            Save-YnsJson "$dir\yns.lock" @{}
            $file="$dir\main.yns"
        }
        if (!$file -or !$file.EndsWith('.yns')) { throw 'Specify a .yns filename' }
        $path=Resolve-YnsFile $cwd $file
        [IO.File]::Copy("$root\examples\$template.yns",$path,$false)
        Send-YnsResult @{ok=$true;entry=$path;path=$path} $path
        return
    }
    if ($null -ne $seed -and ($seed -notmatch '^[0-9]+$' -or [decimal]$seed -gt 9007199254740991)) { throw 'Invalid seed' }
    if (($filter -or $null -ne $seed) -and $action -ne 'test') { throw 'Test flags require test' }
    if ($action -eq 'bootstrap' -or !(Test-Path -LiteralPath $compiler)) {
        $msg=& $cli bootstrap
        if ($action -eq 'bootstrap') { Send-YnsResult @{ok=$true;path=$compiler;message=$msg} $msg; return }
    }
    $package=$action -in 'add','packages','remove','lock'
    $dir=$cwd
    if ($file -and !$package) { $dir=[IO.Path]::GetDirectoryName((Resolve-YnsFile $cwd $file)) }
    while ($dir -and !(Test-Path -LiteralPath "$dir\yns.json")) { $dir=[IO.Path]::GetDirectoryName($dir) }
    if (!$dir -and $package) { throw 'Run yns init before managing dependencies' }
    if ($dir) {
        $manifest=Read-YnsJson "$dir\yns.json"
        if ($manifest.edition -and $manifest.edition -ne '1') { throw 'Unsupported edition' }
        if ($action -eq 'packages') { Send-YnsResult @{ok=$true;dependencies=$manifest.dependencies} ''; return }
        $deps=@{}
        foreach($d in $manifest.dependencies.PSObject.Properties){$deps[$d.Name]=$d.Value}
        if ($action -eq 'add') {
            if ($positional[2] -like '@*') {
                $name=$positional[2].Substring(1)
                $catalog=Read-YnsJson "$root\lib\registry.json"
                if ($name -cnotmatch '^[a-z][a-z0-9_-]*$' -or $name -cnotin $catalog.name) { throw 'Unknown bundled package' }
                $positional[2]=Join-Path "$root\lib" ($name+'.yns')
            }
            if (!$positional[2] -or !$positional[2].EndsWith('.yns')) { throw 'Use add NAME FILE.yns' }
            $deps[$file]=Get-YnsRelative $dir (Resolve-YnsFile $cwd $positional[2])
        }
        if ($action -eq 'remove') {
            if (!$deps.ContainsKey($file)) { throw 'Unknown dependency' }
            $deps.Remove($file)
        }
        $old=if(Test-Path -LiteralPath "$dir\yns.lock"){Read-YnsJson "$dir\yns.lock"}else{@{}}
        $lock=@{}
        foreach ($name in $deps.Keys) {
            if ($name -cnotmatch '^[a-z][a-z0-9_-]*$' -or $name -in 'constructor','prototype') { throw 'Invalid package name' }
            $target=Resolve-YnsFile $dir $deps[$name]
            $digest=Get-YnsDigestText $target
            if ($action -ne 'lock' -and !($action -eq 'add' -and $name -eq $file) -and ($old.$name.sha256 -ne $digest -or $old.$name.path -ne $deps[$name])) { throw "Dependency $name changed. Review it before yns lock." }
            $lock[$name]=@{path=$deps[$name];sha256=$digest}
            [Environment]::SetEnvironmentVariable("YNS_DEP_$name",$target,'Process')
        }
        if ($package) {
            $manifest.dependencies=$deps
            Save-YnsJson "$dir\yns.json" $manifest
            Save-YnsJson "$dir\yns.lock" $lock
            Send-YnsResult @{ok=$true;dependencies=$lock} ''
            return
        }
        if (!$file) { $file=Resolve-YnsFile $dir $manifest.entry }
    }
    if (!$file) { throw 'Specify a .yns file or run yns init' }
    if ($positional.Count -gt 2) { throw 'Pass arguments after --' }
    if ($action -in 'symbols','outline') {
        $symbols=@(& $compiler $file outline)
        if ($LASTEXITCODE) { throw 'Outline failed' }
        Send-YnsResult @{ok=$true;symbols=$symbols} ($symbols -join [Environment]::NewLine)
        return
    }
    if ($action -in 'test','verify') { $exe=& $cli testbuild $file; Start-YnsTests $exe; return }
    if ($action -eq 'run' -and !$json) { & $cli run $file @programArgs; return }
    if ($action -eq 'run') {
        $exe=& $cli native $file
        $lines=@(& $exe @programArgs)
        if ($LASTEXITCODE) { throw "Program exited with code $LASTEXITCODE" }
        $text=if($lines.Count){($lines -join "`n")+"`n"}else{''}
        Send-YnsResult @{ok=$true;stdout=$text} $text
        return
    }
    if ($action -eq 'wasm') { $out=& $cli build $file; Send-YnsResult @{ok=$true;path=$out} $out; return }
    if ($action -eq 'build') { $action='native' }
    if ($action -notin 'native','check','cpp') { throw 'Unsupported command. Run yns --help.' }
    $result=& $cli $action $file
    Send-YnsResult @{ok=$true;path=$result} $result
} catch {
    if ($json) { Send-YnsResult @{ok=$false;message=$_.Exception.Message} '' }
    else { [Console]::Error.WriteLine($_.Exception.Message) }
    exit 1
}
