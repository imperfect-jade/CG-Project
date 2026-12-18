"""Render all themes from their manifests and shared art layouts (Pillow, NumPy)."""
import json
import math
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

from preview_mesh import ROOT, load_obj, render_props

OUT = ROOT/'.local/art_release'
LAYOUT = ROOT/'assets/layouts/countryside.json'
PAPER = '#faf3e2'
INK = '#504739'
W, H = 340, 268
CX, CY, SCALE = W/2, 143, 153
STEP = math.pi/3
RING = [(math.cos((i+.5)*STEP),math.sin((i+.5)*STEP)) for i in range(6)]


def font(size):
    for candidate in ('C:/Windows/Fonts/georgia.ttf','/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf'):
        if Path(candidate).exists():
            return ImageFont.truetype(candidate,size)
    return ImageFont.load_default(size=size)


def project(x,y,z):
    return CX+SCALE*(.94*x-.342*z), CY+SCALE*((.342*x+.94*z)*.66-y*.753)


def ground(pattern, textures, x, z, props):
    # Soften the sector joins inside the tile, pinning each exit at the rim.
    radius=np.hypot(x,z)
    angle=np.arctan2(z,x)
    angle+=.16*np.clip(1-radius/.86,0,1)*np.sin(3*angle+3*radius)
    sector=(angle/STEP-.5)%6
    index=np.floor(sector).astype(int)%6
    size=textures['G'].shape[0]
    u,v=np.floor(x*size).astype(int)%size,np.floor(z*size).astype(int)%size
    grass=textures['G'][v,u]
    if 'R' in pattern:
        # The canonical layouts start at the west edge. Bend centres are
        # intersections of the two edge lines, as in the runtime mesh.
        span=pattern.rindex('R')-pattern.index('R')
        dx=x+math.sqrt(3)/2
        if span==3:
            t=dx/math.sqrt(3)
            offset=-z
        else:
            r=.5 if span==1 else 1.5
            t=np.arctan2(dx,z+r)/((3-span)*STEP)
            offset=r-np.hypot(dx,z+r)
        side=np.sign(offset)
        taper=np.where((t>1/12)&(t<11/12),np.sin(np.pi*t),0)
        sweep=taper*np.sin(3*np.pi*t+side*1.2)
        distance=np.abs(offset)-.135-.029*sweep
        beach=.034+taper*(.009+.016*np.cos(4*np.pi*t+side))
        rgb=grass.copy()
        sand=(distance>=0)&(distance<beach)
        rgb[sand]=textures['bank'][v[sand],u[sand]]*(.8+.15*distance[sand]/beach[sand])[:,None]
        water=distance<0
        shallow=np.clip(1+distance[water]/(.064-.014*sweep[water]),0,1)
        rgb[water]=textures['W'][v[water],u[water]]*(1+shallow[:,None]*[.76,.21,.03])
        return Image.fromarray(rgb.clip(0,255).astype('uint8'))
    surfaces={k:textures[k][v,u].copy() for k in set(pattern)}
    if 'V' in surfaces:
        dist=np.full_like(x,2.)
        for i,code in enumerate(pattern):
            if code!='V': continue
            a=(i+1)*STEP
            along=x*math.cos(a)+z*math.sin(a)
            across=z*math.cos(a)-x*math.sin(a)
            across-=.035*math.sin(i+1)*np.sin(math.pi*np.clip(along/.866,0,1))
            dist=np.minimum(dist,np.hypot(np.minimum(along,0),across))
        turf=np.clip((dist-.04)/.035,0,1)[...,None]
        road=surfaces['V']
        surfaces['V']=(1-turf)*(road+[15,12,8])+turf*(road*.54+grass*.46-[8,6,4])
    if 'W' in surfaces:
        for slot,cx,cz,scale,yaw in props:
            if slot!='animal.duckling': continue
            dx,dz=(x-cx)/scale,(z-cz)/scale
            aft=-(dx*math.cos(yaw)+dz*math.sin(yaw))
            span=np.clip((aft-.03)/.05,0,1)*np.clip((.23-aft)/.10,0,1)
            wing=np.abs(-dx*math.sin(yaw)+dz*math.cos(yaw))
            crest=np.exp(-((wing-.021-.35*aft)/.009)**2)*span
            surfaces['W']+=crest[...,None]*[40,33,22]
    # Each neighboring sector blends over a narrow band, with a sandy lip at water.
    rgb=np.zeros((*x.shape,3))
    distance=sector-index
    for i,code in enumerate(pattern):
        mask=index==i
        values=surfaces[code].copy()
        for neighbour,gap in ((pattern[i-1],distance),(pattern[(i+1)%6],1-distance)):
            if neighbour==code: continue
            width=.034/np.maximum(.21,radius)
            blend=np.clip(.5-gap/(2*width),0,.5)[...,None]
            values=values*(1-blend)+surfaces[neighbour]*blend
            if 'W' in (code,neighbour):
                bank=np.clip(1-gap/(1.7*width),0,1)[...,None]
                if code=='W':
                    values=surfaces['W']*(1+bank*[.76,.21,.03])
                else:
                    values=values*(1-bank)+textures['bank'][v,u]*bank*.91
        rgb[mask]=values[mask]
    return Image.fromarray(rgb.clip(0,255).astype('uint8'))


def tile(pattern, textures, props, models, bg=None):
    if bg is None:
        bg=Image.new('RGB',(W,H),PAPER)
    mask=Image.new('L',bg.size)
    ImageDraw.Draw(mask).polygon([project(x,0,z) for x,z in RING],fill=255)
    shadow=Image.new('L',bg.size)
    shadow.paste(mask,(4,17))
    bg.paste('#a48f76',(0,0,W,H),shadow.filter(ImageFilter.GaussianBlur(6)).point(lambda c:round(c*.42)))
    draw=ImageDraw.Draw(bg)
    for i,((x,z),(a,b)) in enumerate(zip(RING,RING[1:]+RING[:1])):
        if (x+a)*.342+(z+b)*.94<=0: continue
        lip='#8aafa4' if pattern[i]=='W' else '#a29e6e'
        for hi,lo,col in [(0,-.035,lip),(-.035,-.12,'#bea383'),(-.12,-.15,'#a98b70')]:
            draw.polygon([project(x,hi,z),project(a,hi,b),project(a,lo,b),project(x,lo,z)],fill=col)
    py,px=np.mgrid[:H,:W]
    u,v=(px-CX)/SCALE,(py-CY)/(.66*SCALE)
    n=.94**2+.342**2
    face=ground(pattern,textures,(.94*u+.342*v)/n,(-.342*u+.94*v)/n,props)
    bg.paste(face,(0,0),mask)
    return render_props(bg,props,models,project,mask)


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    layouts=json.loads(LAYOUT.read_text(encoding='utf8'))['templates']
    manifests=sorted((ROOT/'assets/packs').glob('*/manifest.json'))
    count=len(manifests)
    comparison=Image.new('RGB',(4*W,count*(H+36)),PAPER)
    backdrops=Image.new('RGB',(512*count,384))
    icons=Image.new('RGB',(6*174,3*count*105+62),PAPER)
    idraw=ImageDraw.Draw(icons)
    idraw.text((20,12),'Countryside   /   interface symbols',font=font(25),fill=INK)
    for theme_idx,path in enumerate(manifests):
        root=path.parent
        theme=root.name
        title=theme.replace('_',' ').title()
        manifest=json.loads((root/'manifest.json').read_text(encoding='utf8'))
        textures={k:np.asarray(Image.open(root/v['texture']).resize((192,192),Image.Resampling.LANCZOS),float) for k,v in manifest['terrain'].items()}
        bank=manifest['terrain']['W']['bank']
        textures['bank']=np.asarray(Image.open(root/bank).resize((192,192),Image.Resampling.LANCZOS),float)
        models={k:load_obj(root/v) for k,v in manifest['models'].items()}
        backdrop=Image.open(root/manifest['backgrounds']['board']).convert('RGB').resize((512,384),Image.Resampling.LANCZOS)
        left,top=(512-W)//2,(384-H)//2
        panel=backdrop.crop((left,top,left+W,top+H))
        backdrop.paste(tile('GGFFVV',textures,layouts['GGFFVV'],models,panel),(left,top))
        backdrops.paste(backdrop,(512*theme_idx,0))
        sheet=Image.new('RGB',(4*W,((len(layouts)+3)//4)*(H+31)+60),PAPER)
        draw=ImageDraw.Draw(sheet)
        draw.text((24,12),f'{title}   /   {len(layouts)} tile studies',fill=INK,font=font(27))
        for i,(pattern,props) in enumerate(layouts.items()):
            artwork=tile(pattern,textures,props,models)
            x,y=i%4*W,60+i//4*(H+31)
            sheet.paste(artwork,(x,y))
            draw.text((x+W/2,y+H),pattern,anchor='mt',font=font(19),fill=INK)
            if i<4:
                cy=theme_idx*(H+36)
                comparison.paste(artwork,(x,cy))
                ImageDraw.Draw(comparison).text((x+W/2,cy+H),title+'   /   '+pattern[0],anchor='mt',font=font(17),fill=INK)
        sheet.save(OUT/(theme+'.png'))
        for i,(slot,path) in enumerate(manifest['ui'].items()):
            x,y=i%6*174,62+(3*theme_idx+i//6)*105
            icon=Image.open(root/path).convert('RGBA')
            icons.paste(icon,(x+55,y),icon)
            idraw.text((x+87,y+66),slot,anchor='mt',font=font(15),fill=INK)
    backdrops.save(OUT/'board_backdrops.png')
    comparison.save(OUT/'seasons.png')
    icons.save(OUT/'symbols.png')


if __name__=='__main__':
    main()
