"""Paint seamless RGB countryside surfaces in a 256-texel world-space repeat."""
import math
import random

import numpy as np
from PIL import Image, ImageColor, ImageDraw

SIZE = 256
TERRAINS = ('grass', 'forest', 'water', 'village')
# Shadow, midtone, sunlight, then the local accents for each surface.
PALETTES = {
    False: (
        ('#94aa62','#b6bc71','#dace87','#849951','#e2c86c','#f4e2a4'),
        ('#757a48','#999152','#b5a260','#a8663e','#d7974b','#e1b368'),
        ('#558f93','#72b4aa','#a4cbbb','#77b9b3','#b9ded0','#d9e6c9'),
        ('#b99974','#d1b084','#e4c699','#ba987b','#d8bc9a','#ead1a7')),
    True: (
        ('#86aa73','#a7c488','#c8d59a','#79a06c','#e6d39e','#f5e3bf'),
        ('#628873','#859f79','#a6b58b','#aa9b83','#dcb6ac','#f2d7c5'),
        ('#57959f','#7bb9bc','#abd1c7','#86c2c2','#c8e4d6','#e4eddb'),
        ('#b69c89','#cdb49b','#e1c9ac','#ba9c89','#d8bfac','#efdbc1'))
}


def paint(kind, spring):
    idx = TERRAINS.index(kind)
    rng = random.Random(930 + 11*idx + int(spring))
    shadow, mid, sun, dark, accent, light = PALETTES[spring][idx]
    y,x = np.mgrid[:SIZE,:SIZE]*math.tau/SIZE
    warp = .64*np.sin(x+y)+.31*np.sin(2*x-y)
    bands = np.sin(x-2*y+warp) if kind=='water' else np.sin(2*x+y+warp)
    field = .51*bands + .32*np.sin(x+2*y+.9*np.sin(x-y)) + .17*np.cos(3*x-3*y+warp)
    if kind=='water':
        # Shallow pools and narrow bands of reflected sky share the repeat.
        field += .22*np.maximum(0,np.cos(5*y+x+1.4*np.sin(x)+warp))**4
    field = np.clip(field,-1,1)[...,None]
    center = np.array(ImageColor.getrgb(mid))
    base = center + np.maximum(field,0)*(ImageColor.getrgb(sun)-center)
    base += np.maximum(-field,0)*(ImageColor.getrgb(shadow)-center)
    im = Image.fromarray(base.astype('uint8')).resize((512,512),Image.Resampling.BICUBIC)
    brush = ImageDraw.Draw(im)
    def patch(cx,cy,pts,ink,angle=0):
        c,s = math.cos(angle),math.sin(angle)
        path = [(cx+c*a-s*b,cy+s*a+c*b) for a,b in pts]
        for ox in (-SIZE,0,SIZE):
            for oy in (-SIZE,0,SIZE):
                pixels=[(round(2*(a+ox)),round(2*(b+oy))) for a,b in path]
                brush.polygon(pixels,fill=ink)

    # Jittered clusters leave calm ground between readable silhouettes.
    cells = [(i,j) for i in range(4) for j in range(4)]
    for i,j in cells:
        cx,cy = (i+rng.uniform(.02,.98))*64,(j+rng.uniform(.02,.98))*64
        if kind=='grass':
            for _ in range(rng.randint(2,4)):
                a,b=cx+rng.uniform(-14,14),cy+rng.uniform(-8,8)
                tilt=rng.uniform(-.8,.8)
                patch(a,b,[(-9,-4),(-3,-1),(-3,-8),(1,-2),(7,-7),(3,1),(-2,3)],dark,tilt)
            if (i+j)%3==1:
                for dx,dy in [(0,-3),(-3,1),(3,1)]:
                    patch(cx+dx,cy+dy,[(-3,0),(-1,-2),(2,-2),(3,1),(0,3)],light)
        elif kind=='forest':
            for _ in range(rng.randint(2,4)):
                a,b=cx+rng.uniform(-13,13),cy+rng.uniform(-11,11)
                theta=rng.uniform(0,math.tau)
                leaf=[(-9,0),(-4,-4),(0,-3),(3,-5),(8,-2),(10,1),(3,4),(-4,3)]
                patch(a,b,leaf,rng.choice([dark,accent,accent]),theta)
                patch(a,b,[(-7,0),(1,-1),(7,0),(0,1)],light,theta)
        elif kind=='water':
            span=rng.uniform(16,27)
            for dx,dy,w,tone in [(0,0,span,accent),(7,6,span*.48,light)]:
                patch(cx+dx,cy+dy,[(-w,1),(-.55*w,-2),(0,-3),(.52*w,0),(w,-1),(.6*w,2),(0,1),(-.55*w,1)],tone,.12)
        else:
            for dx,dy,r in [(-9,0,8),(6,-5,9),(4,6,6)]:
                a,b=cx+dx+rng.uniform(-2,2),cy+dy
                stone=[(-r,-1),(-.63*r,-.54*r),(.38*r,-.65*r),(r,-.15*r),(.77*r,.44*r),(-.35*r,.58*r)]
                tilt=rng.uniform(-.45,.45)
                patch(a,b+2,stone,dark,tilt)
                patch(a,b,stone,rng.choice([accent,sun]),tilt)
                patch(a,b,[(-.8*r,-1),(-.55*r,-.44*r),(.33*r,-.54*r),(.12*r,-.3*r)],light,tilt)
    return im.resize((SIZE,SIZE),Image.Resampling.LANCZOS)


def save_textures(folder, spring=False):
    for terrain in TERRAINS:
        paint(terrain,spring).save(folder/(terrain+'.png'))
