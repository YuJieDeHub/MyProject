param([string]$Page='A1Rack',[string]$Output='preview',[string]$Mode='--enable-unsafe-swiftshader')
$dir=(Get-Location).Path
$url=([uri](Join-Path $dir "$Page.html")).AbsoluteUri
$profile=Join-Path $env:TEMP ('racktest-'+[guid]::NewGuid())
$argsList=@('--headless','--no-first-run','--disable-background-networking','--disable-extensions','--no-default-browser-check',("--user-data-dir="+$profile),$Mode,'--window-size=1080,800','--virtual-time-budget=2000',("--screenshot="+$dir+"\$Output.png"),$url)
$run=Start-Process -FilePath 'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe' -ArgumentList $argsList -WindowStyle Hidden -PassThru -RedirectStandardError "$Output.err"
if ($run.WaitForExit(18000)) {$run.ExitCode}
Get-Content "$Output.err" -Tail 3

