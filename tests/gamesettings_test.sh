#!/bin/sh
# Teste da logica das configuracoes por jogo (so JDK).  Uso: sh tests/gamesettings_test.sh
D=$(cd "$(dirname "$0")/.." && pwd); O=$(mktemp -d)
javac -d "$O" "$D/android/app/src/main/java/com/personal/ps1emu/GameSettings.java" "$D/tests/GameSettingsTest.java" 2>&1 | grep -v '^Picked' ; java -cp "$O" com.personal.ps1emu.GameSettingsTest 2>&1 | grep -v '^Picked'; r=$?; rm -rf "$O"; exit $r
