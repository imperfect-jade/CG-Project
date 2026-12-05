"""Generate the Riverbend art pack. Requires numpy and Pillow."""
from pathlib import Path
import math
import random
import numpy as np
from PIL import Image, ImageDraw, ImageColor

PACK = Path(__file__).resolve().parents[1] / 'assets/packs/cozy'
SIZE = 256

def textures():
    # Smooth periodic colour fields; brush clusters wrap on the texture torus.
    y, x = np.mgrid[:SIZE,:SIZE] * (2 * math.pi / SIZE)
    for index, (name, base, stroke) in enumerate([
        ('grass','#abc47e','#cfce88'), ('forest','#76976c','#9ba773'),
        ('water','#65aca9','#abcfba'), ('village','#cbb286','#d8c49b')]):
        rng = random.Random(140 + index)
        variation = np.zeros_like(x)
        for amplitude in (5, 3, 2, 1.5):
            variation += amplitude * np.sin(rng.choice((1,2,3))*x + rng.choice((-2,1,3))*y + rng.random()*6)
        arr = np.array(ImageColor.getrgb(base)) + variation[...,None]*[.9,.85,.45]
        img = Image.fromarray(arr.clip(0,255).astype('uint8'))
        draw = ImageDraw.Draw(img)
        for _ in range(25 if name=='water' else 140):
            cx, cy = rng.randrange(SIZE), rng.randrange(SIZE)
            for _ in range(rng.randint(1,4)):
                px, py = cx+rng.randint(-9,9), cy+rng.randint(-5,5)
                length = rng.randint(6,23) if name=='water' else rng.randint(1,4)
                ink = tuple(round(a*.55+b*.45) for a,b in zip(ImageColor.getrgb(base),ImageColor.getrgb(stroke)))
                for ox in (-SIZE,0,SIZE):
                    for oy in (-SIZE,0,SIZE):
                        xx, yy = px+ox, py+oy
                        draw.line([(xx,yy),(xx+length//2, yy-1),(xx+length,yy-1)],fill=ink)
        img.save(PACK/'textures'/f'{name}.png')

class Mesh:
    def __init__(self):
        self.faces = []

    def hull(self, rings, colors):
        # Horizontal cross sections in increasing height; caps and sides face out.
        n = len(rings[0])
        for lo, hi in zip(rings, rings[1:]):
            for i in range(n):
                j=(i+1)%n
                self.faces.append(([lo[i],hi[i],hi[j],lo[j]],colors[i%len(colors)]))
        self.faces += [(rings[0],colors[0]), (rings[-1][::-1],colors[0])]

    def block(self, x,y,z, w,h,d, color):
        self.hull([[(x+u*w/2,yy,z+v*d/2) for u,v in ((-1,-1),(1,-1),(1,1),(-1,1))]
                   for yy in (y,y+h)],[color])

    def lathe(self, x,z, profile, sides, seed, colors, irregular=.09):
        rng=random.Random(seed)
        angle=rng.random()
        offsets=[rng.uniform(1-irregular,1+irregular) for _ in range(sides)]
        self.hull([[(x+cx+r*offsets[i]*math.cos(angle+2*math.pi*i/sides),y,
                     z+cz+r*offsets[i]*math.sin(angle+2*math.pi*i/sides)) for i in range(sides)]
                   for y,r,cx,cz in profile], colors)

    def save(self, name):
        # Explicit triangles support the engine OBJ subset, including canopy caps.
        verts, faces, materials = {}, [], {}
        for poly, color in self.faces:
            material='pigment_'+color.lstrip('#')
            materials[material]=ImageColor.getrgb(color)
            ids=[verts.setdefault(tuple(round(v,6) for v in p),len(verts)+1) for p in poly]
            faces.append('usemtl '+material)
            faces.extend(f'f {ids[0]} {ids[i]} {ids[i+1]}' for i in range(1,len(ids)-1))
        model=PACK/'models'/name
        vertices=['v '+' '.join(map(str,p)) for p in verts]
        model.with_suffix('.obj').write_text('\n'.join(['mtllib '+name+'.mtl','o '+name]+vertices+faces)+'\n')
        model.with_suffix('.mtl').write_text('\n'.join('newmtl '+k+'\nKd '+' '.join(f'{v/255:.5f}' for v in rgb)+'\n' for k,rgb in materials.items()))

def oak():
    m=Mesh()
    bark=['#805e47','#946e4d']
    m.lathe(0,0,[(0,.04,0,0),(.09,.031,.008,0),(.33,.021,-.02,.01)],7,8,bark)
    for i,(x,z,h,r) in enumerate([(-.10,.01,.35,.125),(.09,.055,.37,.13),(.045,-.09,.41,.12),(-.027,-.003,.472,.145)]):
        m.lathe(0,0,[(.14,.024,0,0),(h-.04,.013,x,z)],6,i,bark)
        palette=[['#96ad62','#8da65b'],['#a5b96b','#b4bc70'],['#8fa867','#a4b56a'],['#b7c875','#bac779']][i]
        m.lathe(x,z,[(h-r*.68,r*.45,0,0),(h-r*.24,r,0,0),(h+r*.30,r*.88,.01,0),(h+r*.77,r*.37,.013,.01)],8,i,palette)
    m.save('tree_round')

def fir():
    m=Mesh()
    m.lathe(0,0,[(0,.03,0,0),(.52,.014,.012,0)],7,2,['#825e47'])
    for j,(y,r,c) in enumerate([(.12,.157,'#477966'),(.215,.15,'#528672'),(.31,.128,'#65967b'),(.40,.094,'#77a382')]):
        m.lathe(.006*j,0,[(y,r*.40,0,0),(y+.012,r,0,0),(y+.07,r*.72,0,0),(y+.19,.008,.006,0)],9,j,[c],.19)
    m.save('tree_pine')

def house(name, roof, shutters, barn=False):
    m=Mesh()
    w,d,h=(.40,.34,.23) if barn else (.36,.27,.24)
    m.block(0,0,0,w+.02,.035,d+.02,'#ad9b83')
    m.block(0,.035,0,w,h-.035,d,'#eddbb8')
    # A gabled prism with projecting eaves, a dark fascia and a clay ridge.
    def gable(width,depth,eave,ridge,colors):
        a,b=width/2,depth/2
        front=[(-a,eave,b),(a,eave,b),(.027,ridge,b)]
        back=[(x,y,-b) for x,y,_ in front]
        m.faces.extend([(front,colors[0]),(back[::-1],colors[0]),
                        ([front[2],front[1],back[1],back[2]],colors[1]),
                        ([front[0],front[2],back[2],back[0]],colors[2]),
                        ([front[1],front[0],back[0],back[1]],colors[2])])
    gable(w,d,h-.003,h+.149,['#e6ceaa']*3)
    gable(w+.064,d+.067,h-.014,h+.168,[roof,roof,roof])
    # Broken rows of clay/slate tiles catch the light along the roof pitch.
    for side in (-1,1):
        eave=side*(w+.064)/2
        for row in range(1,5):
            t=row/5
            xx=eave*(1-t)+.027*t
            yy=h-.014+.182*t
            for col in range(4):
                if (row+col+(1 if side>0 else 0))%3: continue
                z=-d*.40+col*d*.23
                m.faces.append(([(xx,yy+.002,z),(xx,yy+.002,z+.043),
                                (xx+(0.027-eave)*.04,yy+.009,z+.043),(xx+(.027-eave)*.04,yy+.009,z)],
                               '#c88468' if not barn else '#889a9a'))
    m.block(.027,h+.154,0,.025,.015,d+.076,roof)
    m.block(-.09,h+.054,-.055,.046,.14,.047,'#c59d83')
    m.block(-.09,h+.181,-.055,.058,.018,.059,'#9b7666')
    for x in (-w/2+.009,w/2-.009):
        m.block(x,.035,d/2,.014,h-.036,.013,'#af9477')
    m.block(-.045,.026,d/2,.076,.146,.014,'#785e50')
    m.block(-.045,.027,d/2+.009,.053,.13,.009,shutters)
    for x in (.10,-.13):
        m.block(x,.127,d/2+.007,.060,.068,.008,'#655f51')
        m.block(x,.134,d/2+.013,.038,.053,.004,'#99bcb3')
        for sign in (-1,1):
            m.block(x+sign*.040,.125,d/2+.008,.016,.070,.012,shutters)
        m.block(x,.12,d/2+.011,.084,.008,.022,'#e8d6b3')
    for z in (-.073,.065):
        m.block(w/2,.113,z,.009,.065,.059,'#71908a')
    m.block(-.045,0,d/2+.036,.106,.016,.069,'#b6aa94')
    if barn:
        # An open timber bay gives the outbuilding a different footprint.
        for z in (-.12,.12):
            m.block(-.291,0,z,.018,.16,.018,'#987754')
        m.faces.append(([(-.315,.16,.16),(-.19,.22,.16),(-.19,.22,-.16),(-.315,.16,-.16)],roof))
    m.save(name)

def bankside():
    m=Mesh()
    for x,z,r,h in [(0,0,.069,.07),(.073,.024,.041,.042),(-.042,.048,.031,.034)]:
        m.lathe(x,z,[(0,r*.73,0,0),(h*.4,r,0,0),(h,r*.39,.006,-.004)],7,4,['#a4aaa0','#b8b9a6'])
    m.save('shore_stones')
    m=Mesh()
    rng=random.Random(9)
    for i in range(11):
        x,z=rng.uniform(-.04,.04),rng.uniform(-.04,.04)
        h=rng.uniform(.068,.16)
        m.lathe(x,z,[(0,.007,0,0),(h,.0015,x*.75,z*.75)],3,i,['#a5aa67','#879961'])
        if i%3==0:
            m.lathe(x*1.75,z*1.75,[(h*.85,.006,0,0),(h+.016,.005,0,0)],5,i,['#a58054'])
    m.save('reeds')
    m=Mesh()
    for i in range(8):
        x,z=rng.uniform(-.07,.07),rng.uniform(-.05,.05)
        h=rng.uniform(.027,.055)
        m.lathe(x,z,[(0,.0027,0,0),(h,.0015,.005,0)],3,i,['#879759'])
        m.lathe(x+.005,z,[(h,.003,0,0),(h+.004,.012,0,0),(h+.007,.004,0,0)],5,i,
                ['#f3e2a5' if i%3 else '#dfbd66'])
    m.save('meadow_flowers')

if __name__=='__main__':
    textures()
    oak()
    fir()
    bankside()
    house('cottage','#bd705a','#71958a')
    house('byre','#758d91','#ac8062',True)
