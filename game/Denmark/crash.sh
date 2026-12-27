# crash.sh <km/h> : builds nothing; runs the crash test in the packaged game and makes one picture of it
cd $HOME/workspace/game2/game/Denmark; DKX="-DkCrash=${1:-60} $2" bash p.sh "" "" 80 | grep -E "DK (crash|house|start|no-smash)|peak|exit|Fatal|Assert|Error" | cut -c1-220; python - <<'P'
from PIL import Image
import os
m=Image.new('RGB',(1920,1200)); d='../../build/Windows/Denmark/Saved/DkTest/'
for i in range(8):
    if os.path.exists(f'{d}crash{i+1}.png'): m.paste(Image.open(f'{d}crash{i+1}.png').convert('RGB').resize((640,400)),(i%3*640,i//3*400))
m.save('../../data/crash.png')
P
