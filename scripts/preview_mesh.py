from pathlib import Path
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT=Path(__file__).resolve().parents[1]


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
