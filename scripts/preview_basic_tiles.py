"""Render four pure Hexhaven tile studies using the cozy pack. Requires NumPy and Pillow."""
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

from preview_cozy import PACK, ROOT, load, render_props

OUTPUT = ROOT / '.local/basic_tiles'
PAPER = '#faf0d9'
WIDTH, HEIGHT = 1100, 870
SCALE = 451
CENTER = (WIDTH / 2, HEIGHT * .555)
TERRAINS = [('G', 'grass', '草地'), ('F', 'forest', '林地'),
            ('W', 'water', '水系'), ('V', 'village', '聚落')]
# Instances use the same radius-one footprint and Y-up coordinates as the pack.
LAYOUTS = {
    'G': [('wildflowers', x, z, scale, yaw) for x,z,scale,yaw in [
        (-.51,-.27,1.25,.4),(-.42,-.33,.82,1.4),(.33,-.45,.78,.3),
        (.45,.15,1.20,1.2),(.56,.23,.95,-.5),(-.25,.48,1.55,.8),
        (-.37,.40,.9,2.5),(-.16,.55,.75,1.5)]],
    'F': [('maple_gold',-.41,-.34,1.12,.5), ('tree_pine',.02,-.49,1.08,1.3),
          ('tree_round',.42,-.21,1.00,-1.2), ('maple_gold',.52,.14,.76,.1),
          ('tree_round',-.49,.11,.86,2.1), ('maple_gold',-.32,.42,.79,-1.4),
          ('fawn',.22,.46,1.12,.40), ('fawn',.01,.10,.89,2.67)],
    'W': [('shore_stones',-.40,.24,1.02,.55),('reeds',-.45,.20,1.18,1.5),
          ('shore_stones',.38,-.38,.68,.2),('reeds',.40,-.40,.74,.9),
          ('duckling',.27,.17,1.08,.20), ('duckling',.012,.11,.86,.37),
          ('duckling',-.20,-.02,.81,.61)],
    'V': [('cottage',-.39,-.21,1.04,-.62), ('byre',.035,-.51,.95,.24),
          ('cottage',.43,.25,.85,.76),('meadow_flowers',-.31,.38,.94,.6)]
}


def project(x,y,z):
    return (CENTER[0]+SCALE*(.94*x-.342*z), CENTER[1]+SCALE*((.342*x+.94*z)*.66-y*.753))


def surface(code, texture, x, z):
    pixels = np.asarray(Image.open(PACK/'textures'/f'{texture}.png').convert('RGB'))
    tz, tx = np.floor(z*145).astype(int)%256, np.floor(x*145).astype(int)%256
    rgb = pixels[tz,tx].astype(float)
    if code == 'V':
        # Paths lead from a small common to the exact midpoint of each village edge.
        distance = np.full(x.shape, 2.)
        edge = math.sqrt(3)/2
        for direction in range(6):
            angle = direction * math.pi/3
            along = x*math.cos(angle)+z*math.sin(angle)
            across = z*math.cos(angle)-x*math.sin(angle)
            bend = .042*(-1)**direction*np.sin(math.pi*np.clip(along/edge,0,1))
            distance = np.minimum(distance, np.hypot(np.minimum(along,0),across-bend))
        track = np.minimum(distance-.052, np.hypot(x,z)-.126)
        blend = np.clip(track/.035,0,1)[...,None]
        turf = np.asarray(Image.open(PACK/'textures/grass.png'))[tz,tx]
        rgb = (1-blend)*(rgb+[19,16,10]) + blend*(.55*rgb+.45*turf-[9,7,5])
    elif code == 'W':
        # Local shallow beds sit inside the six open edges.
        shoal = sum(np.exp(-((x-a)**2+(z-b)**2)/.022)
                    for a,b in [(-.40,.24),(.38,-.38)])
        rgb += shoal[...,None]*[32,16,2]
        for a,b in [(-.4,.24),(.38,-.38)]:
            dist = np.hypot(x-a,(z-b)*1.3)
            for radius in (.135,.178):
                arc=np.maximum(0,(x-a)/radius+.28)*np.exp(-((dist-radius)/.004)**2)
                rgb += np.minimum(arc,1)[...,None]*[20,18,12]
        # Two short crests trail the stern, aligned with each duck's heading.
        for name, cx, cz, scale, yaw in LAYOUTS['W']:
            if name != 'duckling':
                continue
            dx, dz = (x-cx)/scale, (z-cz)/scale
            aft = -(dx*math.cos(yaw)+dz*math.sin(yaw))
            lateral = np.abs(-dx*math.sin(yaw)+dz*math.cos(yaw))
            span = np.clip((aft-.03)/.05,0,1)*np.clip((.21-aft)/.11,0,1)
            crest = np.exp(-((lateral-.023-.36*aft)/.005)**2)
            rgb += (crest*span)[...,None]*[44,35,20]
    return Image.fromarray(rgb.clip(0,255).astype('uint8'))


def render_tile(code, texture, models):
    bg=Image.new('RGB',(WIDTH,HEIGHT),PAPER)
    vertices=[(math.cos(math.pi/6+i*math.pi/3),math.sin(math.pi/6+i*math.pi/3)) for i in range(6)]
    top=[project(x,0,z) for x,z in vertices]
    mask=Image.new('L',bg.size)
    ImageDraw.Draw(mask).polygon(top,fill=255)
    shadow=Image.new('L',bg.size)
    shadow.paste(mask,(11,65))
    bg.paste('#a18b70',(0,0,WIDTH,HEIGHT),shadow.filter(ImageFilter.GaussianBlur(17)).point(lambda c:round(c*.37)))
    draw=ImageDraw.Draw(bg)
    for i,(x,z) in enumerate(vertices):
        nx,nz=vertices[(i+1)%6]
        if (x+nx)*.342+(z+nz)*.94<=0:
            continue
        strata=[(0,-.035,'#8fa7a0' if code=='W' else '#a29a67'),
                (-.035,-.144,'#b49878'),(-.144,-.17,'#9d8064')]
        for high,low,color in strata:
            draw.polygon([project(x,high,z),project(nx,high,nz),
                          project(nx,low,nz),project(x,low,z)],fill=color)
    py,px=np.mgrid[:HEIGHT,:WIDTH]
    u=(px-CENTER[0])/SCALE
    v=(py-CENTER[1])/(.66*SCALE)
    norm=.94**2+.342**2
    bg.paste(surface(code,texture,(.94*u+.342*v)/norm,(-.342*u+.94*v)/norm),(0,0),mask)
    return render_props(bg,LAYOUTS[code],models,project,receiver=mask).resize((660,522),Image.Resampling.LANCZOS)


def main():
    OUTPUT.mkdir(parents=True,exist_ok=True)
    models={name:load(name) for props in LAYOUTS.values() for name,*_ in props}
    sheet=Image.new('RGB',(1320,1148),PAPER)
    draw=ImageDraw.Draw(sheet)
    # The board label falls back to the pack's English terrain ID on systems without CJK.
    font_path=next((p for p in ['C:/Windows/Fonts/msyh.ttc','/System/Library/Fonts/PingFang.ttc',
                    '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc'] if Path(p).exists()),None)
    font=ImageFont.truetype(font_path,30) if font_path else ImageFont.load_default(size=30)
    for i,(code,texture,label) in enumerate(TERRAINS):
        tile=render_tile(code,texture,models)
        tile.save(OUTPUT/f'{texture}.png')
        x,y=(i%2)*660,(i//2)*574
        sheet.paste(tile,(x,y))
        draw.text((x+330,y+529),f'{label if font_path else texture}   ·   {code*6}',anchor='mt',
                  font=font,fill='#605549')
    sheet.save(OUTPUT/'four_terrains.png')


if __name__=='__main__':
    main()
