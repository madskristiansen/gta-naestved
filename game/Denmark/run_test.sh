#!/bin/bash
# usage: run_test.sh "<shots>" ["E,N" drive target] [maxseconds]   -> Saved/DkTest/*.png and a log summary
P="$(cygpath -m "$HOME")/workspace/game2/game/Denmark"; rm -f "$P"/Saved/DkTest/*.png; mkdir -p "$P/Saved/DkTest"
A=(); [ -n "$1" ] && A+=("-DkShots=$1"); [ -n "$2" ] && A+=("-DkDrive=$2")
timeout ${3:-400} "$HOME/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "$P/Denmark.uproject" -game -windowed -ResX=1600 -ResY=900 -nosplash -unattended -log -abslog="$P/Saved/DkTest.log" "${A[@]}" $DKX
echo "exit $?"; grep -aE " DK |Error:|Fatal|Assertion|Unhandled" "$P/Saved/DkTest.log" | sed 's/^\[[^]]*\]\[[^]]*\]//' | cut -c1-330 | tail -${4:-40}; ls "$P/Saved/DkTest"
