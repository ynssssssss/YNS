# Repository-local Windows setup. No PATH, registry or profile changes.
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    if (!$env:YNS_DESKTOP){ & .\setup-native.ps1 }
    & .\yns.cmd bootstrap
    if($LASTEXITCODE){throw 'Compiler bootstrap failed'}
    & .\yns.cmd test examples/budget.yns --changed --json
    if($LASTEXITCODE){throw 'Budget smoke test failed'}
    'Ready. Run .\yns.cmd init ledger expenses'
} finally {Pop-Location}
