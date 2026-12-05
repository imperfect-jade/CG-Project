"""Render a fixed art-review board from the on-disk pack. Requires numpy and Pillow."""
from pathlib import Path
import math
import random
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT=Path(__file__).resolve().parents[1]
PACK=ROOT/'assets/packs/cozy'
W,H=1500,1050
S=185
CX,CY=W/2,520
def project(x,y,z):
    return (CX+S*(.94*x-.342*z), CY+S*(.342*x+.94*z)*.66-y*S*.753)

def load(name):
    return load_obj(PACK/'models'/f'{name}.obj')


def load_obj(path):
    lines=path.read_text().splitlines()
    material_name=next(line.split(maxsplit=1)[1] for line in lines if line.startswith('mtllib '))
    colors={}
    for line in (path.parent/material_name).read_text().splitlines():
        data=line.split()
        if data and data[0]=='newmtl': key=data[1]
        if data and data[0]=='Kd': colors[key]=np.array(data[1:],float)*255
    vertices,faces=[],[]
    for line in lines:
        data=line.split()
        if not data: continue
        if data[0]=='v': vertices.append([float(n) for n in data[1:]])
        if data[0]=='usemtl': key=data[1]
        if data[0]=='f': faces.append((np.array([vertices[int(i)-1] for i in data[1:]]),colors[key]))
    return faces

def render_props(bg, props, models, projection, receiver=None):
    width, height = bg.size
    shadows=Image.new('L',(width,height))
    sd=ImageDraw.Draw(shadows)
    all_faces=[]
    sun = np.array([-.67,.74,-.27])
    sun /= np.linalg.norm(sun)
    ambient = np.array([.83,.82,.82])
    direct = np.array([.29,.235,.15])
    for name,a,b,k,theta in props:
        cs,sn=math.cos(theta),math.sin(theta)
        for p,color in models[name]:
            xx=k*(p[:,0]*cs-p[:,2]*sn)+a
            zz=k*(p[:,0]*sn+p[:,2]*cs)+b
            yy=k*p[:,1]
            world=np.stack((xx,yy,zz),axis=1)
            normal=np.cross(world[1]-world[0],world[2]-world[0])
            normal/=max(1e-12,np.linalg.norm(normal))
            brightness=ambient+direct*max(0,normal@sun)+.04*normal[1]
            all_faces.append((world,(color*brightness).clip(0,255)))
            sd.polygon(list(zip(*projection(xx-yy*sun[0]/sun[1],0,zz-yy*sun[2]/sun[1]))), fill=92)
    shade=np.array(shadows.filter(ImageFilter.GaussianBlur(3.6)))/255
    if receiver is not None:
        shade *= np.asarray(receiver) / 255
    pixels=np.array(bg)
    pixels=(pixels*(1-shade[...,None]*[.61,.48,.45])).astype('uint8')
    # Depth buffer preserves overlapping foliage, windows and roof slopes.
    depth=np.full((height,width),-np.inf)
    for world,col in all_faces:
        xx,yy,zz=world.T
        px,py=projection(xx,yy,zz)
        z=(.342*xx+.94*zz)*.753+yy*.66
        x0,x1=max(0,int(min(px))),min(width,int(max(px))+2)
        y0,y1=max(0,int(min(py))),min(height,int(max(py))+2)
        if x1<=x0 or y1<=y0: continue
        iy,ix=np.mgrid[y0:y1,x0:x1]
        den=(py[1]-py[2])*(px[0]-px[2])+(px[2]-px[1])*(py[0]-py[2])
        if abs(den)<1e-8: continue
        a=((py[1]-py[2])*(ix+.5-px[2])+(px[2]-px[1])*(iy+.5-py[2]))/den
        b=((py[2]-py[0])*(ix+.5-px[2])+(px[0]-px[2])*(iy+.5-py[2]))/den
        c=1-a-b
        value=a*z[0]+b*z[1]+c*z[2]
        local=depth[y0:y1,x0:x1]
        use=(a>=0)&(b>=0)&(c>=0)&(value>=local)
        local[use]=value[use]
        pixels[y0:y1,x0:x1][use]=col
    return Image.fromarray(pixels)

def river(z):
    return -.22+.43*np.sin(z*1.18+.25)

def main():
    y,x=np.mgrid[:H,:W]
    u=(x-CX)/S
    v=(y-CY)/(.66*S)
    wx,wz=.94*u+.342*v,-.342*u+.94*v
    # Assemble a seven-tile cluster. Grade earth strata on the exposed cut.
    cells=[(math.sqrt(3)*(q+r/2),1.5*r) for q,r in [(0,0),(1,0),(0,1),(-1,1),(-1,0),(0,-1),(1,-1)]]
    mask=Image.new('L',(W,H))
    terrain=Image.new('RGB',(W,H))
    ground=ImageDraw.Draw(terrain)
    side_mask=Image.new('L',(W,H))
    for a,b in sorted(cells,key=lambda p:project(*[p[0],0,p[1]])[1]):
        ring=[(a+math.cos(math.pi*(i/3+1/6)),b+math.sin(math.pi*(i/3+1/6))) for i in range(6)]
        for i,(xx,zz) in enumerate(ring):
            nx,nz=ring[(i+1)%6]
            for high,low,col in [(0,-.045,(145,146,97)),(-.045,-.18,(168,136,102)),(-.18,-.235,(146,118,94))]:
                poly=[project(xx,high,zz),project(nx,high,nz),project(nx,low,nz),project(xx,low,zz)]
                ground.polygon(poly,fill=col)
                ImageDraw.Draw(side_mask).polygon(poly,fill=255)
        ImageDraw.Draw(mask).polygon([project(xx,0,zz) for xx,zz in ring],fill=255)
    shadow=Image.new('L',(W,H))
    shadow.paste(mask,(11,43))
    bg=Image.new('RGB',(W,H),'#faf0d9')
    bg.paste('#928975',(0,0,W,H),shadow.filter(ImageFilter.GaussianBlur(23)).point(lambda c:c*.45))
    bg.paste(terrain,(0,0),side_mask)
    tx=(wx*145).astype(int)%256
    tz=(wz*145).astype(int)%256
    surf={n:np.asarray(Image.open(PACK/'textures'/f'{n}.png'))[tz,tx].astype(float) for n in ('grass','forest','water','village')}
    def blend(a,b,ratio):
        k=np.clip(ratio,0,1)[...,None]
        return a*(1-k)+b*k
    distance=np.abs(wx-river(wz)) + .019*np.sin(10*wz)+.013*np.sin(17*wz+2*wx)
    rgb=blend(surf['grass'],surf['forest'],(-wx-1+.24*np.cos(3*wz))*2)
    lane=np.abs(wx-(1.28+.20*np.sin(2*wz)))
    rgb=blend(rgb,surf['village'],(.15-lane)*28)
    rgb=blend(rgb,surf['village'],(.385-distance)*32)
    water=blend(surf['water'],np.array([188,211,178]),(distance-.17)*3.8)
    rgb=blend(rgb,water,(.32-distance)*95)
    bg.paste(Image.fromarray(np.uint8(rgb)),(0,0),mask)
    rng=random.Random(49)
    models={n:load(n) for n in ('cottage','byre','tree_round','maple_gold','tree_pine','shore_stones','reeds','meadow_flowers')}
    props=[('cottage',.96,-1.42,1.6,-.24),('byre',1.82,-.28,1.14,.32),
           ('cottage',.95,.43,1.5,.31),('byre',.97,1.64,1.28,-.4)]
    def inside(a,b):
        px,py=project(a,0,b)
        return 0<=px<W and 0<=py<H and mask.getpixel((int(px),int(py)))
    for _ in range(240):
        a,b=rng.uniform(-2.2,2),rng.uniform(-2.2,2.1)
        if a>-.48 and not (a>1.75 and b<0): continue
        if abs(a-river(b))<.53 or not all(inside(a+dx,b+dz) for dx,dz in [(.22,0),(-.22,0),(0,.22),(0,-.22)]): continue
        if any(math.hypot(a-c,b-d)<.38 for _,c,d,_,_ in props): continue
        props.append((rng.choice(['tree_round','maple_gold','tree_pine' if b<0 else 'maple_gold']),a,b,rng.uniform(.87,1.57),rng.uniform(-3,3)))
    for b in [-1.79,-.96,-.63,.26,.44,1.31,1.49,1.81]:
        for _ in range(3):
            z=b+rng.uniform(-.09,.09)
            a=river(z)+(.32 if b>0 else -.33)+rng.uniform(-.04,.04)
            if inside(a,z):
                props.append((rng.choice(['shore_stones','reeds','reeds']),a,z,rng.uniform(.9,1.35),rng.uniform(0,6)))
    for _ in range(60):
        a,b=rng.uniform(-2.2,2.2),rng.uniform(-2.2,2.2)
        if abs(a-river(b))<.43 or not inside(a,b) or abs(a-(1.28+.2*math.sin(2*b)))<.2: continue
        if any(math.hypot(a-c,b-d)<.3 for _,c,d,_,_ in props): continue
        props.append(('meadow_flowers',a,b,1.2,rng.uniform(0,6)))
    rendered=render_props(bg, props, models, project)
    result=rendered.crop((190,115,1310,900)).resize((1000,700),Image.Resampling.LANCZOS)
    out=ROOT/'.local/cozy_riverbend.png'
    out.parent.mkdir(exist_ok=True)
    result.save(out)

if __name__=='__main__':
    main()
