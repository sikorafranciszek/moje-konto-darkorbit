# Inside the Windows for the tests: runs each jobs\<name>.sh that appears in the shared folder with bash, one after another.
# The output goes to jobs\<name>.out while it runs, and the exit code to jobs\<name>.exit at the end.
$jobs = '\\host.lan\Data\jobs'
$bash = 'C:\tools\git\bin\bash.exe'
while ($true) {
    try {
        [IO.File]::WriteAllText("$jobs\alive.txt", [DateTime]::UtcNow.ToString('o'))
        $job = Get-ChildItem "$jobs\*.sh" -ErrorAction Stop | Sort-Object Name | Select-Object -First 1
        if ($job) {
            $name = $job.BaseName
            New-Item -ItemType Directory -Force C:\jobs | Out-Null
            Copy-Item $job.FullName "C:\jobs\$name.sh" -Force
            Remove-Item $job.FullName -Force
            $p = Start-Process $bash -ArgumentList '--login', "/c/jobs/$name.sh" -WorkingDirectory C:\jobs -RedirectStandardOutput "C:\jobs\$name.out" -RedirectStandardError "C:\jobs\$name.err" -WindowStyle Hidden -PassThru
            $null = $p.Handle # Or the exit code isn't kept
            while (-not $p.WaitForExit(2000)) {
                Copy-Item "C:\jobs\$name.out" "$jobs\$name.out" -Force -ErrorAction SilentlyContinue
                [IO.File]::WriteAllText("$jobs\alive.txt", [DateTime]::UtcNow.ToString('o'))
            }
            Get-Content "C:\jobs\$name.out", "C:\jobs\$name.err" -Encoding UTF8 -ErrorAction SilentlyContinue | Set-Content "$jobs\$name.out" -Encoding UTF8
            [IO.File]::WriteAllText("$jobs\$name.exit", [string] $p.ExitCode)
        }
    } catch { }
    Start-Sleep -Seconds 1
}
