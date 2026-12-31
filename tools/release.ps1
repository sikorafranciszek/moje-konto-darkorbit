# Packs the version from src\version.h into out\release: the zip for people, and the program with its signed description for updates.
# With -Publish it also makes the release on GitHub, with the notes from the file given in -Notes.
param([switch]$Publish, [string]$Notes)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
$version = [regex]::Match((Get-Content src\version.h -Raw), 'VERSION "([\d.]+)"').Groups[1].Value
& cmd /c '.\build.bat' | Out-Null
if ($LASTEXITCODE) { throw 'The build failed' }
$program = 'out\MYDO.exe'
# Otherwise it would find itself too old after each update
$inside = (Get-Item $program).VersionInfo.FileVersion
if ($inside -ne $version) { throw "The program says $inside instead of $version" }
$out = 'out\release'
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
$folder = New-Item -ItemType Directory "$out\MYDO"
Copy-Item $program, README.md, THIRD-PARTY.txt $folder
$zip = "$out\MYDO-$version.zip"
Compress-Archive -Path $folder -DestinationPath $zip
Copy-Item $program "$out\MYDO.exe"
& "$PSScriptRoot\sign.ps1" "$out\MYDO.exe" $version "$out\update.txt"
Get-FileHash $zip | ForEach-Object { "$($_.Hash.ToLower())  $(Split-Path $_.Path -Leaf)" }
if (-not $Publish) { return }
if (git status --porcelain) { throw 'Commit and push the changes first' }
git fetch -q origin
if ((git rev-parse HEAD) -ne (git rev-parse origin/main)) { throw 'Push the changes first' }
gh release create "v$version" $zip "$out\MYDO.exe" "$out\update.txt" --title "MYDO $version" --notes-file $Notes
