param($root,$Source,$Output)
    $flags = @('--driver-mode=g++','-std=c++17','-fwrapv','-ffp-contract=off','-I',"$root\src",'-D_CRT_SECURE_NO_WARNINGS','-Wno-parentheses-equality')
    $driver = $env:YNS_WASI_CXX
    if (!$driver) { $driver = "$root\.tools\wasi30\bin\clang++.exe" }
    $flags += @('-O3','-fno-exceptions','-o',$Output)
    & $driver @flags $Source
    if ($LASTEXITCODE) { throw "Clang failed for $Source" }
