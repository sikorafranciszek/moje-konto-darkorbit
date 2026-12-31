# Writes the signed description of a program for updates: sign.ps1 <program> <version> <update.txt>
param([string]$program, [string]$version, [string]$out)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Security, System.Core
$private = [Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes("$env:USERPROFILE\.moje-konto-darkorbit\release-key.dat"), $null, 'CurrentUser')
$key = [Security.Cryptography.CngKey]::Import($private, [Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
$program = (Resolve-Path $program).Path
$text = "moje-konto-darkorbit 1`n$version`n$((Get-FileHash $program -Algorithm SHA256).Hash.ToLower())`n$((Get-Item $program).Length)`n"
$signer = New-Object Security.Cryptography.ECDsaCng $key
$signer.HashAlgorithm = [Security.Cryptography.CngAlgorithm]::Sha256
$signature = $signer.SignData([Text.Encoding]::UTF8.GetBytes($text))
$path = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($out)
[IO.File]::WriteAllText($path, $text + [Convert]::ToBase64String($signature) + "`n", (New-Object Text.UTF8Encoding $false))
"signed $version"
