#!/bin/bash
# Builds and runs all tests, from Git Bash with Node 22. No account is used. Test windows open for about a minute.
# tests/docker/run.sh runs them in a Windows of their own instead, then nothing opens here. BUILT: they are already built.
# ONLY="sale click": just those. MANY: how many at a time at most. SLOW=3: waits three times as long for what has to happen, on a slow computer.
# BROWSER: more arguments for the pages, like --disable-webgl where there's no graphics card and the planet behind the login would take all of the processor.
cd "$(dirname "$0")/.." || exit 1; mkdir -p out/tests
[ -n "$BUILT" ] || cmd //c 'tests\build_tests.bat' > out/tests/build.txt 2>&1 || { cat out/tests/build.txt; exit 1; }
exe="$PWD/out/MYDO.exe"; ocx="$(cygpath -w "$APPDATA/DarkBot/lib/DarkFlash.ocx")"; T="$(cygpath -m "$PWD/out/tests")"; failed=0
node tests/make_as3_swf.js out/tests/game60.swf; node tests/make_as3_swf.js out/tests/busy.swf 100; node tests/make_3d_swf.js out/tests/space.swf 100; node tests/make_3d_swf.js out/tests/space_lose.swf 100 lose
room(){ while [ "$(jobs -rp | wc -l)" -ge "${MANY:-99}" ]; do sleep 0.3; done; }
run(){ [ -z "$ONLY" ] || [[ " $ONLY " == *" $1 "* ]] || return 0; local s=$SECONDS; "${@:2}" > "out/tests/$1.txt" 2>&1 || { echo "FAILED $1"; tail -5 "out/tests/$1.txt"; return 1; }; echo "ok $1 ($((SECONDS-s)) s)"; }
# Only calculations, all at once
p=(); room; run game_call out/tests/game_call_test.exe & p+=($!)
room; run parts out/tests/parts_test.exe tests & p+=($!)
room; run palladium out/tests/palladium_test.exe & p+=($!)
room; run world out/tests/world_test.exe & p+=($!)
room; run collector out/tests/collector_test.exe & p+=($!)
for x in "${p[@]}"; do wait $x || failed=1; done
run fast out/tests/fast_test.exe || failed=1
# These measure time, so one after another
run fps out/tests/fps_test.exe "$ocx" "$(cygpath -w "$PWD/out/tests/game60.swf")" || failed=1
run busy out/tests/busy_test.exe "$ocx" "$(cygpath -w "$PWD/out/tests/busy.swf")" || failed=1
room; run hidden out/tests/hidden_test.exe "$ocx" "$(cygpath -w "$PWD/out/tests/space.swf")" & i=$!
room; run reopen out/tests/reopen_test.exe "$ocx" "$(cygpath -w "$PWD/out/tests/space.swf")" "$(cygpath -w "$PWD/out/tests/space_lose.swf")" "$(cygpath -w "$PWD/out/tests/game60.swf")" & r=$!
# Windows with nothing in common, three at a time
start(){ local p=() n x; for n in "$@"; do room; run start_$n node tests/start.js "$exe" out/tests/parts_test.exe "$T/start_$n" $n & p+=($!); done; for x in "${p[@]}"; do wait $x || failed=1; done; }
start kept update wrong
room; run place node tests/page_place.js "$exe" tests/tree.ps1 tests/size.ps1 "$T/place" & c=$! # The longest one
room; run sale out/tests/sale_test.exe & e=$! # Mostly waits
room; run click out/tests/click_test.exe & h=$!
[ -f tests/local/run.sh ] && . tests/local/run.sh # Those that are only on this computer
start unsigned none silent
start waiting
room; run bot_screen node tests/bot_screen.js "$exe" tests/shot.ps1 "$T" & j=$!
room; run watch_bot node tests/watch_bot.js "$exe" tests/tree.ps1 tests/shot.ps1 "$T" & k=$!
room; run auctions node tests/drive.js "$exe" tests/shot.ps1 "$T" auctions & a=$!
room; run game node tests/drive.js "$exe" tests/shot.ps1 "$T" game & b=$!
sleep 1; room; run no_flash node tests/no_flash.js "$exe" tests/shot.ps1 "$T/no_flash" "$(cygpath -m "$APPDATA/DarkBot/lib/DarkFlash.ocx")" & d=$!
wait $r || failed=1; wait $i || failed=1; wait $j || failed=1; wait $k || failed=1; wait $a || failed=1; wait $b || failed=1; wait $c || failed=1; wait $d || failed=1; wait $e || failed=1; wait $h || failed=1
[ -z "$local_tests" ] || for x in $local_tests; do wait $x || failed=1; done
run load_again node tests/load_again.js "$exe" tests/tree.ps1 tests/shot.ps1 "$T" || failed=1
[ $failed = 0 ] && echo "ALL PASSED"; exit $failed
