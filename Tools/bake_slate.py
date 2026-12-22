"""Bake the 12×6 slate floor into one texture for the mobile HUD."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageEnhance
import random
root=Path(__file__).resolve().parents[1]/'Content/Street'
source=Image.open(root/'SlateTile.jpg').convert('RGB')
tile=128
board=Image.new('RGB',(12*tile,6*tile))
rng=random.Random(1976)
for row in range(6):
    for col in range(12):
        side=320
        x=rng.randrange(source.width-side+1);y=rng.randrange(source.height-side+1)
        piece=source.crop((x,y,x+side,y+side)).resize((tile,tile),Image.Resampling.LANCZOS)
        piece=piece.rotate(90*rng.randrange(4))
        piece=ImageEnhance.Brightness(piece).enhance(.84+rng.random()*.16)
        draw=ImageDraw.Draw(piece)
        draw.line((0,0,tile-1,0),fill=(7,12,15),width=2)
        draw.line((0,0,0,tile-1),fill=(7,12,15),width=2)
        draw.line((2,2,tile-1,2),fill=(48,62,67),width=1)
        draw.line((2,2,2,tile-1),fill=(37,50,55),width=1)
        board.paste(piece,(col*tile,row*tile))
board.save(root/'SlateBoard.jpg',quality=92,optimize=True,subsampling=0)
