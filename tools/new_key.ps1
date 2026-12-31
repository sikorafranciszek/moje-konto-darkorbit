# Makes the key that signs releases, once. It stays in your user folder, encrypted by Windows for your account, and never goes to the repository.
# Without it no update can be signed any more, then everybody has to download the next version by hand.
Add-Type -AssemblyName System.Security, System.Core
$file = "$env:USERPROFILE\.moje-konto-darkorbit\release-key.dat"
if (Test-Path $file) { throw "There is a key already: $file" }
New-Item -ItemType Directory -Force (Split-Path $file) | Out-Null
$options = New-Object Security.Cryptography.CngKeyCreationParameters
$options.ExportPolicy = [Security.Cryptography.CngExportPolicies]::AllowPlaintextExport
$key = [Security.Cryptography.CngKey]::Create([Security.Cryptography.CngAlgorithm]::ECDsaP256, $null, $options)
$private = $key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
[IO.File]::WriteAllBytes($file, [Security.Cryptography.ProtectedData]::Protect($private, $null, 'CurrentUser'))
$public = $key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob)
"Put this in KEY in src\update.cpp:"
[BitConverter]::ToString($public[8..71]).Replace('-', '').ToLower()
