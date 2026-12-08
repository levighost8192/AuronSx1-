#!/bin/sh
# v37: simula toques no TouchControls (com um "Android de mentira" em tests/androidstub) + testa PadLayout/PadGeometry. So JDK.  Uso: sh tests/touchedit_test.sh
D=$(cd "$(dirname "$0")/.." && pwd); P=$D/android/app/src/main/java/com/personal/ps1emu; O=$(mktemp -d)
javac -nowarn -d "$O" $(find "$D/tests/androidstub" -name '*.java') "$P/PadLayout.java" "$P/PadGeometry.java" "$P/PadMath.java" "$P/Pad.java" "$P/TouchControls.java" "$D/tests/PadLayoutTest.java" "$D/tests/TouchEditTest.java" 2>&1 | grep -v '^Picked\|^Note:'
r1=$(java -cp "$O" com.personal.ps1emu.PadLayoutTest 2>&1 | grep -v '^Picked'); echo "layout: $r1"
r2=$(java -cp "$O" com.personal.ps1emu.TouchEditTest 2>&1 | grep -v '^Picked'); echo "$r2"
rm -rf "$O"; case "$r1$r2" in *FALH*) exit 1;; esac; exit 0
