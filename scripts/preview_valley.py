"""Render seven legal placements from the valley pack at 2x, then resolve to 1024x768."""
import json
import math

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from preview_art_packs import LAYOUT, OUT, RING, ROOT, STEP
from preview_cozy import load_obj, render_props

SCALE = 335
SIZE = (2048,1536)


def project(x,y,z):
    return 1024+SCALE*(.94*x-.342*z), 772+SCALE*((.342*x+.94*z)*.66-.753*y)


def main():
    root = ROOT/'assets/packs/valley'
    pack = json.loads((root/'manifest.json').read_text(encoding='utf8'))
    layouts = json.loads(LAYOUT.read_text(encoding='utf8'))['templates']
    models = {k:load_obj(root/path) for k,path in pack['models'].items()}
    textures = {k:np.asarray(Image.open(root/entry['texture'])) for k,entry in pack['terrain'].items()}
    backdrop = Image.open(root/pack['backgrounds']['board']).resize(SIZE)
    mask = Image.new('L',SIZE)
    board = Image.new('RGB',SIZE)
    sides = ImageDraw.Draw(backdrop)
    placements = [('GGGGGG',0), ('GGGWWW',4), ('WWWWWW',0), ('FFFWWW',3),
                  ('FFFVVV',2), ('GGGVVV',5), ('GGWWVV',0)]
    props = []
    for i,(pattern,turn) in enumerate(placements):
        angle = (i+1)*STEP
        radius = math.sqrt(3) if i<6 else 0
        cx,cz = radius*math.cos(angle),radius*math.sin(angle)
        c,s = math.cos(turn*STEP),math.sin(turn*STEP)
        for key,x,z,scale,yaw in layouts[pattern]:
            props.append((key,cx+c*x-s*z,cz+s*x+c*z,scale,yaw+turn*STEP))
        ring = [(cx+x,cz+z) for x,z in RING]
        top = [project(x,0,z) for x,z in ring]
        ImageDraw.Draw(mask).polygon(top,fill=255)
        for j,((x,z),(a,b)) in enumerate(zip(ring,ring[1:]+ring[:1])):
            if i==6 or (j-i)%6 in (2,3,4) or .342*(x+a-2*cx)+.94*(z+b-2*cz)<=0:
                continue
            for hi,lo,tone in [(0,-.036,'#9a885e'),(-.036,-.21,'#ae8864'),(-.21,-.24,'#8a6852')]:
                sides.polygon([project(x,hi,z),project(a,hi,b),project(a,lo,b),project(x,lo,z)],fill=tone)
        left,upper = [int(min(v))-2 for v in zip(*top)]
        right,bottom = [int(max(v))+3 for v in zip(*top)]
        py,px = np.mgrid[upper:bottom,left:right]
        u,v = (px-1024)/SCALE,(py-772)/(.66*SCALE)
        wx,wz = (.94*u+.342*v)/(.94**2+.342**2),(-.342*u+.94*v)/(.94**2+.342**2)
        indices = np.floor(np.arctan2(wz-cz,wx-cx)/STEP-.5).astype(int)
        zone = np.array(list(pattern))[(indices-turn)%6]
        rgb = np.empty((*zone.shape,3),dtype='uint8')
        for code in set(pattern):
            texture = textures[code]
            n = texture.shape[0]
            selected = zone==code
            rgb[selected] = texture[np.floor(wz[selected]*n).astype(int)%n,np.floor(wx[selected]*n).astype(int)%n]
        local = Image.new('L',(right-left,bottom-upper))
        ImageDraw.Draw(local).polygon([(x-left,y-upper) for x,y in top],fill=255)
        board.paste(Image.fromarray(rgb),(left,upper),local)
    shadow = Image.new('L',SIZE)
    shadow.paste(mask,(19,78))
    backdrop.paste('#605141',(0,0,*SIZE),shadow.filter(ImageFilter.GaussianBlur(32)).point(lambda a:a*.31))
    backdrop.paste(board,(0,0),mask)
    scene = render_props(backdrop,props,models,project,mask)
    OUT.mkdir(parents=True,exist_ok=True)
    scene.resize((1024,768),Image.Resampling.LANCZOS).save(OUT/'valley_board.png')


if __name__=='__main__':
    main()
