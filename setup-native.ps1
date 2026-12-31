# Optional x64 Windows toolchain. Nothing is registered machine-wide.
$ErrorActionPreference = 'Stop'
$desktop = Join-Path $PSScriptRoot '.tools/desktop'
New-Item -ItemType Directory -Force -Path $desktop | Out-Null

function Get-YnsArchive($url, $file, $digest, $algorithm = 'SHA256') {
    $path = Join-Path $desktop $file
    if (!(Test-Path -LiteralPath $path)) {
        curl.exe -fsSL --retry 3 $url -o $path
        if ($LASTEXITCODE) { throw "Failed to download $file" }
    }
    if ((Get-FileHash -LiteralPath $path -Algorithm $algorithm).Hash -ne $digest) {
        throw "Checksum mismatch in $path"
    }
    return $path
}

function Expand-YnsArchive($file, [string[]]$patterns) {
    tar.exe -xf $file -C $desktop @patterns
    if ($LASTEXITCODE) { throw "Could not unpack $file" }
}

$packages = @(
    '68398668-2749-47a9-a7be-0f777acfa4bf/aa79883c5534acad5f506f66a6e4f40c0a1f89b6867c3733d82583c34d7f0b30/Microsoft.VC.14.44.17.14.Tools.HostX64.TargetX64.Res.base.enu.vsix'
    '67cf767c-5e71-47c2-a54a-cd5631e28942/9135b03c0df53c7a0aa9bef7230a1c2ff4263a0ee7baa7e419d034f484f6bb56/Microsoft.VC.14.44.17.14.CRT.x64.Store.base.vsix'
    'c610cd8c-801b-44b8-a80a-82cc382aeb43/852382a9aa73502b7849c1bcadfb603ba7175c4e8b60e6aba03c7de711d4ece5/Microsoft.VC.14.44.17.14.CRT.Headers.base.vsix'
    '67cf767c-5e71-47c2-a54a-cd5631e28942/f01f701a7bcd9587a340898c851424f6a52bb913a70c185ff0d5bf0288c5831a/Microsoft.VC.14.44.17.14.CRT.x64.Desktop.base.vsix'
    '68398668-2749-47a9-a7be-0f777acfa4bf/fb0eb9097fcac86ae264917fa543aecb6ab88c6656f29d912de56bfde802c541/Microsoft.VC.14.44.17.14.Tools.HostX64.TargetX64.base.vsix'
)
foreach ($package in $packages) {
    $parts = $package.Split('/')
    $archive = Get-YnsArchive "https://download.visualstudio.microsoft.com/download/pr/$package" $parts[2] $parts[1]
    Expand-YnsArchive $archive 'Contents/*'
}
$link = Join-Path $desktop 'Contents/VC/Tools/MSVC/14.44.35207/bin/Hostx64/x64/link.exe'
$signature = Get-AuthenticodeSignature $link
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notlike 'CN=Microsoft Corporation,*') {
    throw 'Invalid Microsoft linker signature'
}

$version = '10.0.26100.9457'
$sdk = @{
    'microsoft.windows.sdk.cpp.x64' = '/jGLVgSrtNwzFgT555FP3YuISYkr+sMoj5KkOwwTk+VlSc9TloEoosYnCxPC3j7GcfSyVF3WDOGTRJc3Vz6QGg=='
    'microsoft.windows.sdk.cpp' = '/a5F/u7SsHhxxUrEhLG+9FTnT/CC7JpkCAGWDfi2LTppKktfBxdW85coVnwoxYyLZ1H0xq+RYWhMsOBBC6/4Ww=='
}
foreach ($id in $sdk.Keys) {
    $digest = [BitConverter]::ToString([Convert]::FromBase64String($sdk[$id])).Replace('-','')
    $archive = Get-YnsArchive "https://api.nuget.org/v3-flatcontainer/$id/$version/$id.$version.nupkg" "$id.zip" $digest SHA512
    Expand-YnsArchive $archive 'c/*'
}
