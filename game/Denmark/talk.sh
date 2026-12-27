cd $HOME/workspace/game2/game/Denmark; DKX=-DkTalk bash p.sh "" "" 100 60 | cut -c1-200 | grep -E "says|people|done|Error|peak|exit|height"; python - <<'P'
from PIL import Image
import os
m=Image.new('RGB',(1920,1200)); d='../../build/Windows/Denmark/Saved/DkTest/'
for i in range(8):
    if os.path.exists(f'{d}talk{i}.png'): m.paste(Image.open(f'{d}talk{i}.png').convert('RGB').resize((640,400)),(i%3*640,i//3*400))
m.save('../../data/talk.png')
P
