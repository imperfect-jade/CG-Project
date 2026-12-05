"""Build the orchard theme and both sets of optional HUD artwork."""
import json
import math
from pathlib import Path
import shutil

import numpy as np
from PIL import Image, ImageDraw

import generate_cozy_sample as art

COZY = art.PACK
SPRING = COZY.parent / 'orchard'
ICONS = ('terrain.G', 'terrain.F', 'terrain.W', 'terrain.V', 'quest.minimum',
         'quest.exact', 'quest.flag', 'state.match', 'state.boundary', 'state.open',
         'reward.score', 'reward.tiles', 'state.failed', 'score.contact', 'score.growth',
         'score.critical', 'reward.milestone', 'reward.quest')


def write_json(path, data):
    path.write_text(json.dumps(data, indent=2, ensure_ascii=False)+'\n', encoding='utf8')


def icon(slot, spring):
    """Draw in a 64-unit grid, then antialias into a transparent 64 px PNG."""
    scale = 4
    im = Image.new('RGBA', (64*scale,64*scale))
    d = ImageDraw.Draw(im)
    ink, cream, accent = ('#365655','#fff6df','#e0a6aa') if spring else ('#624c3d','#fff2c9','#dfa455')
    def xy(points):
        return [(x*scale,y*scale) for x,y in points]
    def poly(points, color):
        d.polygon(xy(points),fill=color)
    def line(points, color, width):
        d.line(xy(points),fill=color,width=width*scale,joint='curve')
    def ellipse(box, color):
        d.ellipse(tuple(v*scale for v in box),fill=color)
    d.rounded_rectangle((4*scale,4*scale,60*scale,60*scale),radius=16*scale,fill=ink)
    d.rounded_rectangle((7*scale,7*scale,57*scale,57*scale),radius=14*scale,outline=accent,width=scale)
    if slot=='terrain.G':
        poly([(18,42),(16,27),(29,35),(32,18),(37,34),(49,25),(43,43)],cream)
    elif slot=='terrain.F':
        line([(32,31),(32,47)],cream,5)
        for box in [(16,24,34,39),(29,23,47,39),(22,15,42,34)]:
            ellipse(box,accent)
    elif slot=='terrain.W':
        for y in (24,34,43):
            line([(15,y),(22,y-3),(32,y+1),(42,y-3),(49,y)],cream,3)
    elif slot=='terrain.V':
        poly([(15,31),(32,17),(49,31)],accent)
        poly([(20,32),(44,32),(44,46),(20,46)],cream)
        poly([(29,36),(35,36),(35,46),(29,46)],ink)
    elif slot in ('quest.minimum','quest.exact'):
        if slot=='quest.minimum':
            line([(22,17),(42,26),(22,35)],cream,4)
        else:
            line([(21,26),(43,26)],cream,4)
        line([(21,42),(43,42)],cream,4)
    elif slot=='quest.flag':
        line([(22,17),(22,48)],cream,4)
        poly([(24,17),(47,20),(39,26),(47,32),(24,31)],accent)
    elif slot=='state.match':
        line([(16,32),(27,42),(48,20)],cream,5)
    elif slot=='state.boundary':
        line([(20,18),(20,46)],cream,4)
        line([(44,18),(44,46)],cream,4)
        line([(29,32),(35,32)],accent,4)
    elif slot=='state.open':
        line([(16,32),(45,32)],cream,4)
        line([(34,21),(46,32),(34,43)],cream,4)
    elif slot=='state.failed':
        line([(21,21),(43,43)],'#ffb5a6',5)
        line([(43,21),(21,43)],'#ffb5a6',5)
    elif slot=='score.contact':
        line([(14,26),(24,20),(31,25),(31,39),(24,44),(14,38),(14,26)],cream,3)
        line([(34,25),(41,20),(51,26),(51,38),(41,44),(34,39)],accent,3)
    elif slot=='score.growth':
        line([(19,44),(30,34),(38,36),(47,20)],cream,4)
        line([(36,21),(47,19),(48,30)],cream,3)
    elif slot=='score.critical':
        poly([(33,13),(19,35),(29,35),(25,50),(46,26),(34,28),(41,13)],cream)
    elif slot=='reward.milestone':
        poly([(15,45),(15,38),(25,38),(25,32),(35,32),(35,25),(47,25),(47,45)],cream)
        line([(38,22),(38,15),(46,17),(38,20)],accent,2)
    elif slot=='reward.quest':
        poly([(21,18),(44,18),(44,46),(21,46)],cream)
        line([(25,32),(30,38),(40,26)],ink,3)
        line([(27,18),(38,18)],accent,4)
    elif slot=='reward.score':
        poly([(32+(17 if i%2==0 else 8)*math.sin(i*math.pi/5),
               32-(17 if i%2==0 else 8)*math.cos(i*math.pi/5)) for i in range(10)],cream)
    else:
        for y,c in ((37,accent),(28,cream)):
            poly([(16,y-4),(31,y-12),(47,y-4),(47,y+5),(32,y+13),(16,y+5)],c)
    return im.resize((64,64),Image.Resampling.LANCZOS)


def blossom(name, ivory):
    mesh=art.Mesh()
    bark=['#816950','#967756']
    mesh.lathe(0,0,[(0,.033,0,0),(.17,.022,.014,0),(.33,.013,-.01,0)],8,3,bark)
    colors=(['#c8ce9d','#e6e3bc','#f4eacc'] if ivory else ['#d797a4','#edb2ba','#ffced0'])
    for i,(x,z,y,r) in enumerate([(-.115,.03,.255,.113),(.105,.05,.30,.125),
                                  (.025,-.10,.337,.118),(-.043,.008,.395,.144)]):
        mesh.lathe(0,0,[(.116,.019,0,0),(y-.01,.009,x,z)],6,i,bark)
        mesh.lathe(x,z,[(y-.048,r*.42,0,0),(y-.018,r*.96,0,0),
                        (y+.014,r,.006,0),(y+.044,r*.73,.004,0),
                        (y+.062,r*.28,0,.006)],10,i,[colors[min(i//2+1,2)],colors[i//2]])
        for j in range(7):
            a=j*math.tau/7+i
            xx,zz=x+math.cos(a)*r*.89,z+math.sin(a)*r*.89
            mesh.lathe(xx,zz,[(y+.016,.009,0,0),(y+.024,.021,0,0),
                              (y+.031,.012,0,0)],5,j,[colors[-1]])
    mesh.save(name)


def build():
    autumn=json.loads((COZY/'manifest.json').read_text(encoding='utf8'))
    autumn.update(name='河湾 · 金枫午后',ui={key:'ui/'+key+'.png' for key in ICONS})
    spring={**autumn,'id':'orchard','name':'花溪 · 春日果园','models':dict(autumn['models'])}
    for root, manifest in [(COZY,autumn),(SPRING,spring)]:
        for sub in ('textures','models','ui'):
            (root/sub).mkdir(parents=True,exist_ok=True)
        for key,path in manifest['ui'].items():
            icon(key,root==SPRING).save(root/path)
    # Reuse authored farmhouse/animal proportions. Change seasonal materials on disk.
    palette={'c97b5c':'81a6a0','989383':'977d91','c78e72':'98b9a8','aa735d':'718f87',
             'afa998':'ba9db1','867f73':'856d83','f3d9aa':'f5e7d6','71958a':'dcaaa2',
             '687e59':'568675','798958':'699982','869863':'83ab89','a2ad77':'a2c29b',
             '9577cb':'8276bb','df5965':'d87891'}
    for slot,path in autumn['models'].items():
        if slot in ('tree.broadleaf','tree.broadleaf_alt'):
            continue
        source=COZY/path
        shutil.copyfile(source,SPRING/path)
        lines=source.with_suffix('.mtl').read_text().splitlines()
        for i,line in enumerate(lines):
            if line.startswith('newmtl pigment_'):
                tone=palette.get(line.split('_')[-1])
                if tone:
                    lines[i+1]='Kd '+' '.join(f'{int(tone[k:k+2],16)/255:.5f}' for k in (0,2,4))
        (SPRING/path).with_suffix('.mtl').write_text('\n'.join(lines)+'\n')
    try:
        art.PACK=SPRING
        for slot,name,ivory in [('tree.broadleaf','cherry',False),('tree.broadleaf_alt','pear',True)]:
            blossom(name,ivory)
            spring['models'][slot]='models/'+name+'.obj'
    finally:
        art.PACK=COZY
    # Periodic spring surfaces preserve the spatial scale of the autumn pack.
    colors={'G':(168,201,147),'F':(116,157,131),'W':(119,187,197),'V':(213,191,166)}
    yy,xx=np.mgrid[:256,:256]*math.tau/256
    for code,entry in spring['terrain'].items():
        original=np.asarray(Image.open(COZY/entry['texture']),float)
        grain=original-original.mean(axis=(0,1))
        rgb=colors[code]+grain*.72+(2*np.sin(2*xx-yy))[...,None]
        im=Image.fromarray(rgb.clip(0,255).astype('uint8'))
        if code in 'GF':
            draw=ImageDraw.Draw(im)
            rng=np.random.default_rng(18 if code=='G' else 31)
            for x,y in rng.integers(0,256,size=(32,2)):
                for dx in (-256,0,256):
                    for dy in (-256,0,256):
                        a,b=int(x+dx),int(y+dy)
                        draw.polygon([(a-2,b),(a,b-1),(a+2,b-2),(a+1,b+1)],fill='#d4c7b5')
        im.save(SPRING/entry['texture'])
    for root,manifest in [(COZY,autumn),(SPRING,spring)]:
        write_json(root/'manifest.json',manifest)


if __name__=='__main__':
    build()
