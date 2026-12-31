# Check an extracted release with only Windows and the configured C++ tools.
param([Parameter(Mandatory=$true)][string]$Archive)
$ErrorActionPreference='Stop'
$root = Split-Path -Parent $PSScriptRoot
$work = Join-Path $root ('build\isolated-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force $work | Out-Null
tar.exe -xf $Archive -C $work
if ($LASTEXITCODE) { throw 'Source archive extraction failed' }
$oldPath=$env:Path
$oldTools=$env:YNS_DESKTOP
$oldCompiler=$env:YNS_CC
Push-Location $work
try {
    if (!$env:YNS_DESKTOP) { $env:YNS_DESKTOP="$root\.tools\desktop" }
    $env:YNS_CC=$null
    $env:Path="$env:SystemRoot\System32;$env:SystemRoot\System32\WindowsPowerShell\v1.0;$env:SystemRoot"
    if (Get-Command node.exe,clang.exe,clang++.exe,lld-link.exe -ErrorAction SilentlyContinue) { throw 'Unexpected compiler on PATH' }
    & .\yns.cmd bootstrap
    if ($LASTEXITCODE) { throw 'Bootstrap failed' }
    $program = & .\yns.cmd run examples/agent.yns
    if ($LASTEXITCODE -or ($program -join '|') -ne 'Selected job 2|55|7.0') { throw "Unexpected agent output $program" }
    & .\yns.cmd test examples/events.yns
    if ($LASTEXITCODE) { throw 'Native tests failed' }
    & .\tests\windows.ps1 -Quick
    $saved=$env:YNS_DESKTOP
    $env:YNS_DESKTOP="$work\no-toolchain"
    try {
        & .\tests\agent.ps1 -NoMSVC
        & .\bench\proof.ps1 -Output "$work\build\agent-proof.json"
    } finally { $env:YNS_DESKTOP=$saved }
    'Standalone package passed'
} finally {
    $env:Path=$oldPath
    $env:YNS_DESKTOP=$oldTools
    $env:YNS_CC=$oldCompiler
    Pop-Location
}
