#!/bin/bash
# Builds the tests here and runs them in a Windows of their own, in Docker. Nothing opens on this desktop.
# run.sh              all tests
# ONLY='sale click' run.sh   just those
# run.sh '<command>'  only that, from the folder of the project, like: run.sh 'out/tests/palladium_test.exe'
# run.sh stop         shuts that Windows down, it takes 8 GB of memory while it's on. The next run starts it again.
# Needs Docker Desktop on Windows 11. The first time Windows is installed, which takes a while. Its screen: http://127.0.0.1:8006
cd "$(dirname "$0")/../.." || exit 1
export MSYS_NO_PATHCONV=1
here=out/docker; jobs=$here/jobs; mkdir -p $jobs out/tests
say(){ echo "[docker] $*"; }
[ "$1" = stop ] && { docker compose -f tests/docker/compose.yaml stop 2>&1 | tail -1; exit; }

# The module for virtual machines isn't loaded by itself, and it's gone when Docker starts again
wsl.exe -d docker-desktop -u root -- sh -c '[ -e /dev/kvm ] || modprobe kvm_amd 2>/dev/null || modprobe kvm_intel; [ -e /dev/kvm ]' || { say "no virtualization in Docker"; exit 1; }
if [ ! -f $here/tools/node/node.exe ]; then
    mkdir -p $here/tools/node && cp "$(command -v node).exe" $here/tools/node/node.exe && cp -r "$(cygpath -u "$(git --exec-path)")/../../.." $here/tools/git || exit 1
fi
[ "$(docker inspect -f '{{.State.Running}}' mydo-tests-windows 2>/dev/null)" = true ] || { rm -f $jobs/*; say "starting Windows"; docker compose -f tests/docker/compose.yaml up -d 2>&1 | tail -1; }

cmd="ONLY='$ONLY' ${MANY:+MANY=$MANY} bash tests/run.sh"; [ -n "$1" ] && cmd="$1"
unset MSYS_NO_PATHCONV
# Only what changed since the last time
newer(){ [ ! -f "$1" ] || [ -n "$(find src tests ui icon build.bat tools.bat -newer "$1" -type f ! -path 'tests/docker/*' ! -name '*.js' ! -name '*.sh' ! -name '*.ps1' -print -quit)" ]; }
if newer out/MYDO.exe; then say "building the program"; cmd //c '.\build.bat' > out/tests/build.txt 2>&1 || { cat out/tests/build.txt; exit 1; }; fi
if newer out/tests/built; then
    say "building the tests"; rm -f out/tests/built; touch out/tests/building
    cmd //c 'tests\build_tests.bat' > out/tests/build.txt 2>&1 || { cat out/tests/build.txt; exit 1; }
    mv out/tests/building out/tests/built
fi
# The key of the releases stays here, only the description of the made-up update that it signs goes along
rm -rf $here/pack; mkdir -p $here/pack/out/tests $here/pack/src
cp out/MYDO.exe $here/pack/out/ && cp out/tests/*.exe $here/pack/out/tests/ && cp src/version.h $here/pack/src/ && cp -r tests $here/pack/ || exit 1
if [ -f "$USERPROFILE/.moje-konto-darkorbit/release-key.dat" ]; then
    cp out/MYDO.exe $here/fresh.exe && printf 'another one' >> $here/fresh.exe
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/sign.ps1 $here/fresh.exe 99.0.0 $here/pack/out/signed.txt > /dev/null; rm -f $here/fresh.exe
fi
[ -f "$APPDATA/DarkBot/lib/DarkFlash.ocx" ] && cp "$APPDATA/DarkBot/lib/DarkFlash.ocx" $here/pack/
printf '%s' "$cmd" > $here/pack/command.txt
tar cf $here/sent.tar -C $here/pack . && rm -rf $here/pack $here/back.tar

alive(){ [ -f $jobs/alive.txt ] && [ $(( $(date +%s) - $(stat -c %Y $jobs/alive.txt) )) -lt 30 ]; }
alive || say "waiting for Windows"; for ((i = 0; i < 1800; i++)); do alive && break; sleep 2; done; alive || { say "Windows doesn't answer"; exit 1; }
job=$(date +%H%M%S); cp tests/docker/guest.sh $jobs/$job.tmp && mv $jobs/$job.tmp $jobs/$job.sh
shown=0
show(){ # Whole lines that weren't there yet
    [ -f $jobs/$job.out ] && tr -d '\r' < $jobs/$job.out | sed '1s/^\xef\xbb\xbf//' > $here/seen.txt || return
    local n; n=$(wc -l < $here/seen.txt); [ $n -gt $shown ] && { head -n $n $here/seen.txt | tail -n +$((shown + 1)); shown=$n; }
}
while [ ! -f $jobs/$job.exit ]; do sleep 1; show; alive || { say "Windows stopped answering"; exit 1; }; done
sleep 1; show; code=$(cat $jobs/$job.exit)
rm -rf $here/results; mkdir -p $here/results; [ -f $here/back.tar ] && tar --warning=no-timestamp -xf $here/back.tar -C $here/results
rm -f $jobs/$job.* $here/sent.tar $here/back.tar $here/seen.txt
say "exit $code, what the tests wrote is in $here/results"; exit $code
