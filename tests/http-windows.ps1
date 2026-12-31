# Only exercise loopback, including the explicit address argument.
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$exe=& "$root\yns.cmd" native "$root\examples\service.yns"
if($LASTEXITCODE){ throw 'HTTP example did not compile' }
$listener=[Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback,0)
$listener.Start()
$port=$listener.LocalEndpoint.Port
$listener.Stop()
$info=[Diagnostics.ProcessStartInfo]::new()
$info.FileName=$exe
$info.Arguments="$port 4 127.0.0.1"
$info.CreateNoWindow=$true
$info.UseShellExecute=$false
$info.RedirectStandardOutput=$true
$child=[Diagnostics.Process]::Start($info)
$base="http://127.0.0.1:$port"
try {
    $answer=''
    for($i=0;$i -lt 20;$i++){
        try { $answer=Invoke-RestMethod "$base/health" -TimeoutSec 2; break }
        catch { Start-Sleep -Milliseconds 100 }
    }
    if ($answer -ne 'ready') {throw 'Health request failed'}
    $body='Hi '+[char]0x4E16+[char]0x754C
    $echo=Invoke-RestMethod "$base/echo" -Method Post -Body ([Text.Encoding]::UTF8.GetBytes($body)) -ContentType 'text/plain; charset=utf-8' -TimeoutSec 3
    if ($echo -ne $body) {throw 'Echo mismatch'}
    $status=200
    try { Invoke-RestMethod "$base/missing" -TimeoutSec 3 } catch { $status=[int]$_.Exception.Response.StatusCode }
    if ($status -ne 400) {throw 'Error response mismatch'}
    if ((Invoke-RestMethod "$base/health" -TimeoutSec 3) -ne 'ready') {throw 'Last request failed'}
    if (!$child.WaitForExit(5000) -or $child.ExitCode -ne 0 -or $child.StandardOutput.ReadToEnd().Trim() -ne 'Served 4') {throw 'Shutdown failed'}
    'MSVC HTTP server passed'
} finally {
    if (!$child.HasExited){$child.Kill()}
    $child.Dispose()
}
