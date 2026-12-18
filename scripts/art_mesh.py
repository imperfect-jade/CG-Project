import math
import random
from PIL import ImageColor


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

    def save(self, name, pack):
        # Explicit triangles support the engine OBJ subset, including canopy caps.
        verts, faces, materials = {}, [], {}
        for poly, color in self.faces:
            material='pigment_'+color.lstrip('#')
            materials[material]=ImageColor.getrgb(color)
            ids=[verts.setdefault(tuple(round(v,6) for v in p),len(verts)+1) for p in poly]
            faces.append('usemtl '+material)
            faces.extend(f'f {ids[0]} {ids[i]} {ids[i+1]}' for i in range(1,len(ids)-1))
        model=pack/'models'/name
        vertices=['v '+' '.join(map(str,p)) for p in verts]
        model.with_suffix('.obj').write_text('\n'.join(['mtllib '+name+'.mtl','o '+name]+vertices+faces)+'\n')
        model.with_suffix('.mtl').write_text('\n'.join('newmtl '+k+'\nKd '+' '.join(f'{v/255:.5f}' for v in rgb)+'\n' for k,rgb in materials.items()))

def soft_section(x, y, z, width, depth, radius):
    """Rounded rectangular footprint, counterclockwise in the XZ plane."""
    rx = min(radius, width * .48)
    rz = min(radius, depth * .48)
    ring = []
    for quadrant, (sx, sz) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        for step in range(4):
            angle = (quadrant + step / 3) * math.pi / 2
            ring.append((x + sx * (width / 2 - rx) + rx * math.cos(angle),
                         y, z + sz * (depth / 2 - rz) + rz * math.sin(angle)))
    return ring


def soft_volume(mesh, x, z, sections, color):
    mesh.hull([soft_section(x, y, z, w, d, r) for y, w, d, r in sections], [color])


def arch(mesh, x, bottom, z, width, height, thickness, color):
    """Extrude a round-headed doorway/window along the front of the house."""
    r = width / 2
    spring = bottom + height - r
    profile = [(x-r, bottom), (x+r, bottom)]
    for i in range(11):
        angle = math.pi * i / 10
        profile.append((x+r*math.cos(angle), spring+r*math.sin(angle)))
    front = [(a,b,z) for a,b in profile]
    back = [(a,b,z-thickness) for a,b in profile]
    mesh.faces.extend([(front,color), (back[::-1],color)])
    for i in range(len(front)):
        j = (i+1) % len(front)
        mesh.faces.append(([front[i],back[i],back[j],front[j]],color))


def cottage_window(mesh, x, z, width, sill, shutter):
    arch(mesh,x,sill,z,width,.080,.009,'#af8865')
    arch(mesh,x,sill+.006,z+.002,width-.011,.068,.003,'#ffd89a')
    mesh.block(x,sill+.008,z+.003,.004,.057,.004,'#b8986c')
    mesh.block(x,sill+.041,z+.004,width-.010,.004,.003,'#c1a278')
    for sign in (-1,1):
        arch(mesh,x+sign*(width/2+.011),sill,z-.002,.018,.057,.006,shutter)
    soft_volume(mesh,x,z+.006,[(sill-.015,width+.016,.024,.006),
                               (sill-.003,width+.026,.032,.008)],'#ad7050')
    for i in range(5):
        dx = (i-2)*width*.20
        y = sill + (.005 if i%2 else 0)
        mesh.lathe(x+dx,z+.013,[(y-.008,.009,0,0),(y,.008,0,0),(y+.005,.004,0,0)],
                   5,i,['#839763'])
        if i%2==0:
            mesh.lathe(x+dx,z+.014,[(y+.003,.004,0,0),(y+.008,.006,0,0),(y+.012,.003,0,0)],
                       5,i,['#e9ab88'])


def rounded_form(mesh, center, radii, color, tilt=0, yaw=0, sides=10):
    """A faceted oval with a closed silhouette, oriented along local X."""
    cx, cy, cz = center
    rx, ry, rz = radii
    rings = []
    for latitude in (-83, -49, -15, 20, 55, 83):
        lat = math.radians(latitude)
        ring = []
        for i in range(sides):
            lon = math.tau*i/sides
            x = rx*math.cos(lat)*math.cos(lon)
            y = ry*math.sin(lat)
            z = rz*math.cos(lat)*math.sin(lon)
            xx = x*math.cos(tilt)-y*math.sin(tilt)
            yy = x*math.sin(tilt)+y*math.cos(tilt)
            ring.append((cx+xx*math.cos(yaw)-z*math.sin(yaw), cy+yy,
                         cz+xx*math.sin(yaw)+z*math.cos(yaw)))
        rings.append(ring)
    mesh.hull(rings, [color])


def fawn(pack):
    mesh = Mesh()
    coat = '#b7764b'
    for x in (-.058,.054):
        for side in (-1,1):
            z = side*.031
            step = side*(.012 if x>0 else -.015)
            foot = step-(.014 if x<0 else 0)
            leg = [(0,.010,foot,0),(.016,.009,foot,0),(.070,.009,step,0),
                   (.099,.011,-.007 if x<0 else .005,0),(.143,.019,0,0)]
            mesh.lathe(x,z,leg,7,5,[coat])
            mesh.lathe(x,z,[(0,.011,foot+.002,0),(.012,.009,foot,0)],7,5,['#604d40'])
    rounded_form(mesh, (0,.150,0), (.096,.053,.047),coat)
    rounded_form(mesh, (-.086,.167,0), (.031,.014,.013),'#f5dfb0',tilt=-.65)
    rounded_form(mesh, (.062,.190,0), (.053,.029,.033),coat,tilt=.98)
    rounded_form(mesh, (.090,.236,0), (.049,.040,.034),'#c58958',tilt=-.15)
    rounded_form(mesh, (.126,.229,0), (.027,.020,.024),'#eacda3')
    rounded_form(mesh, (.147,.230,0), (.011,.010,.017),'#584a40')
    for side in (-1,1):
        rounded_form(mesh, (.103,.245,.030*side), (.007,.008,.005),'#40372f',sides=8)
        rounded_form(mesh, (.066,.267,.030*side), (.032,.012,.013),
                     coat,tilt=-.54,yaw=-side*.62)
        rounded_form(mesh, (.068,.272,.031*side), (.021,.007,.009),
                     '#e5b799',tilt=-.54,yaw=-side*.62)
        for x, y in [(-.060,.170),(-.033,.180),(-.006,.185),(-.045,.162)]:
            shell = max(0,1-(x/.096)**2-((y-.150)/.053)**2)
            rounded_form(mesh,(x,y,side*.047*math.sqrt(shell)),(.005,.005,.004),
                         '#f8e8c3',sides=6)
    rounded_form(mesh, (.021,.133,0), (.062,.026,.041),'#efd6aa',sides=8)
    for side in (-1,1):
        rounded_form(mesh,(.121,.237,side*.025),(.011,.004,.004),'#ffe4b9',tilt=-.19,sides=6)
        rounded_form(mesh,(.041,.176,side*.035),(.019,.006,.005),'#ffe4b9',tilt=-.24,sides=6)
    mesh.save('fawn',pack)
