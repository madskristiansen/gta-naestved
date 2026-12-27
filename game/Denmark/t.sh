# t.sh "<shots>" "<drive>" seconds : guarded test run with a short summary
cd $HOME/workspace/game2/game/Denmark; rm -f ../../data/guard.txt; pwsh -NoProfile -File guard.ps1 -Out ../../data/guard.txt &
bash run_test.sh "$1" "$2" $3 200 > ../../data/run.txt 2>&1; wait; cat ../../data/guard.txt; grep -E "^exit|DK |Fatal|Assert|Ensure" ../../data/run.txt | sed 's/LogTemp: Display: //' | cut -c1-330 | tail -60
