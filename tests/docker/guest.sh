#!/bin/bash
# Inside the Windows for the tests: takes what was sent, runs the command given in it and sends back what it wrote
share=//host.lan/Data
rm -rf /c/mydo 2>/dev/null; mkdir -p /c/mydo && cd /c/mydo && tar --warning=no-timestamp -xf $share/sent.tar || { echo "nothing was sent"; exit 1; }
if [ -f DarkFlash.ocx ]; then mkdir -p "$APPDATA/DarkBot/lib" && mv DarkFlash.ocx "$APPDATA/DarkBot/lib/"; fi
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests/docker/screen.ps1 1920 1080 > out/screen.txt
export BUILT=1 MANY=${MANY:-3} SLOW=${SLOW:-3} BROWSER=${BROWSER---disable-webgl} # No graphics card in here
[ -f out/signed.txt ] && export SIGNED="$(cygpath -w "$PWD/out/signed.txt")"
bash -c "$(cat command.txt)"; code=$?
find out/tests -type f \( -name '*.txt' -o -name '*.png' \) -print0 2>/dev/null | tar cf $share/back.tar --null -T - 2>/dev/null
exit $code
