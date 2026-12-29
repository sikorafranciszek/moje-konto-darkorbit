# Gets the part of Microsoft's WebView2 SDK that's needed to build the program
$version = '1.0.4443.33'
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$zip = Join-Path $env:TEMP "webview2-$version.zip"
[Net.ServicePointManager]::SecurityProtocol = 'Tls12'
Invoke-WebRequest "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/$version/microsoft.web.webview2.$version.nupkg" -OutFile $zip -UseBasicParsing
Expand-Archive $zip (Join-Path $here 'sdk') -Force
Remove-Item $zip
"Ready: sdk"
