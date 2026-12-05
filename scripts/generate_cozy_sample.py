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
        ('grass','#c3c580','#e0ca83'), ('forest','#9e995d','#d99855'),
        ('water','#75b4aa','#d1dbc1'), ('village','#d6b580','#ecd29d')]):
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
        if name == 'forest':
            # Small ochre leaves fade into the soil at board scale.
            for _ in range(22):
                cx, cy = rng.randrange(SIZE), rng.randrange(SIZE)
                ink = rng.choice(('#c09d61', '#c8a157', '#b5935b'))
                for ox in (-SIZE, 0, SIZE):
                    for oy in (-SIZE, 0, SIZE):
                        px, py = cx+ox, cy+oy
                        draw.polygon([(px-3,py-1),(px-1,py),(px,py-2),
                                      (px+1,py),(px+3,py),(px,py+2)], fill=ink)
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

def maple(name, colors, seed):
    """Spreading branches carry overlapping tiers with a few visible lobed leaves."""
    mesh = Mesh()
    rng = random.Random(seed)
    bark = ['#886347', '#946e4f']
    mesh.lathe(0, 0, [(0,.037,0,0), (.105,.025,.008,0), (.32,.013,-.018,0)],
               7, seed, bark)
    # Branches fan out at different heights, with a smaller crown above the fork.
    for tier, count in enumerate((4, 3, 1)):
        for i in range(count):
            angle = i*math.tau/count + tier*.86 + rng.uniform(-.15,.15)
            reach = (.114,.074,.015)[tier] * rng.uniform(.84,1.12)
            x, z = reach*math.cos(angle), reach*math.sin(angle)
            y = (.29,.375,.444)[tier] + rng.uniform(-.012,.018)
            r = (.108,.10,.091)[tier] * rng.uniform(.91,1.13)
            mesh.lathe(0,0,[(.12+.04*tier,.019,0,0),(y-.07,.013,x*.46,z*.46),
                            (y+.01,.007,x,z)],6,i,bark)
            # An offset shoulder gives each spray a gently tilted, spreading outline.
            crown = [(y-.056,r*.40,0,0),(y-.025,r*.91,x*.08,z*.08),
                     (y+.009,r,x*.12,z*.12),(y+.040,r*.81,x*.04,z*.04),
                     (y+.062,r*.33,-x*.04,-z*.04)]
            tone = min(tier+1,3)
            mesh.lathe(x,z,crown,8,seed+i+tier,[colors[tone],colors[tier],colors[tone]],.20)
            for j in range(4):
                a = angle+j*math.pi/2+rng.uniform(-.25,.25)
                emit_maple_leaf(mesh,x+math.cos(a)*r*.94,y+.014,z+math.sin(a)*r*.94,
                                a,rng.uniform(.019,.030),colors[tone])
    mesh.save(name)


def emit_maple_leaf(mesh, x, y, z, angle, length, color):
    # A folded, five-lobed spray on the crown edge. Each wedge has its own normal.
    shape = [(0,-.31),(-.58,-.18),(-.95,.17),(-.51,.20),(-.68,.71),
             (-.23,.46),(0,1),(.23,.46),(.68,.71),(.51,.20),(.95,.17),(.58,-.18)]
    ca,sa = math.cos(angle),math.sin(angle)
    points = [(x+length*(v*ca-u*sa),y-length*(.26*v+.27*abs(u)),
               z+length*(v*sa+u*ca)) for u,v in shape]
    center = (x,y+.002,z)
    for i,p in enumerate(points):
        mesh.faces.append(([center,points[(i+1)%len(points)],p],color))

def fir():
    m=Mesh()
    m.lathe(0,0,[(0,.03,0,0),(.52,.014,.012,0)],7,2,['#825e47'])
    for j,(y,r,c) in enumerate([(.12,.157,'#687e59'),(.215,.15,'#798958'),(.31,.128,'#869863'),(.40,.094,'#a2ad77')]):
        m.lathe(.006*j,0,[(y,r*.40,0,0),(y+.012,r,0,0),(y+.07,r*.72,0,0),(y+.19,.008,.006,0)],9,j,[c],.19)
    m.save('tree_pine')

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


def house(name, roof, shutters, barn=False):
    mesh = Mesh()
    width, depth, eave = (.433,.312,.192) if barn else (.362,.286,.213)
    front = depth/2
    soft_volume(mesh,0,0,[(0,width-.006,depth-.006,.034),
                          (.012,width+.009,depth+.009,.041),
                          (.034,width+.005,depth+.005,.040)],'#b4a18b')
    soft_volume(mesh,0,0,[(.029,width-.002,depth-.002,.038),
                          (.048,width,depth,.042),
                          (eave,width-.008,depth-.008,.037)],'#f3d9aa')
    # The rolled edge curves outwards then tapers over several sections to a short ridge.
    roof_w, roof_d = width+.063, depth+.070
    rise = .135 if barn else .181
    rows = [(-.015,.948,.96,.050),(-.011,.987,.99,.058),
            (-.003,1,1,.062),(.006,.995,.998,.062),
            (.12*rise,.94,.974,.068),(.39*rise,.75,.925,.073),
            (.72*rise,.49,.845,.073),(.91*rise,.29,.744,.058),
            (.98*rise,.18,.675,.044),(rise,.105,.60,.028)]
    rings = [soft_section(0,eave+y,0,w*roof_w,d*roof_d,r) for y,w,d,r in rows]
    mesh.hull(rings,[roof])
    # Shallow dormer above the front door. Taper the hood back into the roof.
    door_x = -.040 if barn else -.048
    dormer_z = front + .044
    arch(mesh,door_x,eave-.012,dormer_z,.100,.103,.077,'#ddbd98')
    arch(mesh,door_x,eave+.010,dormer_z+.002,.054,.060,.005,'#886e58')
    arch(mesh,door_x,eave+.015,dormer_z+.004,.041,.049,.005,'#f5d199')
    for i in range(10):
        a,b = (i*math.pi/10,(i+1)*math.pi/10)
        def hood(angle,z,r,height):
            return (door_x+r*math.cos(angle),eave+.029+height*math.sin(angle),z)
        mesh.faces.append(([hood(a,dormer_z+.009,.059,.069),hood(b,dormer_z+.009,.059,.069),
                            hood(b,front-.063,.056,.066),hood(a,front-.063,.056,.066)],
                           '#c78e72' if not barn else '#afa998'))
        mesh.faces.append(([hood(a,dormer_z+.009,.059,.069),hood(b,dormer_z+.009,.059,.069),
                            hood(b,dormer_z+.009,.052,.061),hood(a,dormer_z+.009,.052,.061)],
                           '#aa735d' if not barn else '#867f73'))
    brick='#c19479'
    cx,cz = (.083,-.063) if barn else (-.073,-.045)
    top=eave+rise+.045
    soft_volume(mesh,cx,cz,[(eave+.033,.048,.050,.009),(top-.014,.043,.047,.010),
                            (top-.008,.055,.058,.012),(top,.052,.055,.011)],brick)
    soft_volume(mesh,cx,cz,[(top,.031,.034,.007),(top+.001,.030,.033,.007)],'#78695c')
    door_w = .106 if barn else .079
    arch(mesh,door_x,.017,front+.003,door_w,.153,.011,'#987653')
    arch(mesh,door_x,.020,front+.005,door_w-.014,.142,.005,shutters)
    if barn:
        mesh.block(door_x,.021,front+.006,.004,.128,.003,'#785f49')
    mesh.block(door_x+.021,.067,front+.008,.008,.008,.005,'#e8c47c')
    for i in range(2):
        bottom=.010*i
        soft_volume(mesh,door_x,front+.025-.012*i,[(bottom,door_w+.052-.015*i,.064,.020),
                    (bottom+.010,door_w+.050-.015*i,.062,.019)],'#c6b59a')
    cottage_window(mesh,.088,front+.003,.058,.090,shutters)
    # An amber window on each exposed side also reads from the orbit camera.
    for side in (-1,1):
        for z in (-.057,.047):
            mesh.block(side*(width/2-.001),.085,z,.009,.064,.048,'#aa8c71')
            mesh.block(side*(width/2+.004),.091,z,.004,.052,.039,'#f9d698')
            mesh.block(side*(width/2+.007),.093,z,.003,.047,.004,'#bda07c')
    if barn:
        for z in (-.085,.085):
            mesh.lathe(-.271,z,[(0,.012,0,0),(.137,.010,0,0)],8,2,['#a68c69'])
        soft_volume(mesh,-.226,0,[(.130,.133,.235,.024),(.137,.146,.244,.028),
                                   (.148,.141,.238,.027),(.160,.111,.218,.024)],roof)
    mesh.save(name)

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


def duckling():
    mesh = Mesh()
    rounded_form(mesh, (0,.043,0), (.093,.044,.054), '#e9ae48')
    rounded_form(mesh, (-.074,.055,0), (.040,.021,.028), '#dc9a40', tilt=-.42)
    for side in (-1,1):
        rounded_form(mesh, (-.015,.054,side*.041), (.053,.025,.015), '#f6c661', tilt=-.16)
    rounded_form(mesh, (.055,.103,0), (.052,.055,.050), '#ffdb7a')
    rounded_form(mesh, (.108,.090,0), (.033,.011,.022), '#dc8547')
    for side in (-1,1):
        rounded_form(mesh, (.078,.112,side*.042), (.007,.008,.005), '#483d33', sides=8)
    mesh.save('duckling')


def fawn():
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
    mesh.save('fawn')


def wildflower_patch():
    mesh = Mesh()
    blossoms = [(-.068,-.026,.061,'#e95f67'),(-.032,-.050,.086,'#f28379'),
                (.004,-.021,.073,'#df5965'),(.050,.012,.058,'#9577cb'),
                (.078,.028,.073,'#a183d0'),(-.032,.035,.049,'#ffbc43')]
    for i,(x,z,h,tint) in enumerate(blossoms):
        mesh.lathe(x,z,[(0,.0028,0,0),(h,.0016,.005,0)],5,i,['#799153'])
        leaf = [(x-.020,h*.43,z-.004),(x-.010,h*.38,z+.006),
                (x,h*.35,z),(x-.009,h*.47,z-.006)]
        mesh.faces.append((leaf,'#779754'))
        for j in range(5):
            angle = math.tau*j/5+i
            ca, sa = math.cos(angle), math.sin(angle)
            # A cupped petal with a broad lip and a crease down the middle.
            profile = [(0,0,0),(.011,-.009,.002),(.023,-.010,.006),
                       (.029,0,.008),(.023,.010,.006),(.011,.009,.002)]
            rim = [(x+.005+u*ca-v*sa,h+dy,z+u*sa+v*ca) for u,v,dy in profile]
            fold = (x+.005+.017*ca,h+.001,z+.017*sa)
            for k,point in enumerate(rim):
                mesh.faces.append(([fold,rim[(k+1)%len(rim)],point],tint))
        mesh.lathe(x+.005,z,[(h+.001,.005,0,0),(h+.005,.007,0,0),
                             (h+.009,.004,0,0)],6,i,['#ffda68'])
    mesh.save('wildflowers')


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
    maple('tree_round', ['#bd5949','#d66c48','#e8824d','#f3a061'], 28)
    maple('maple_gold', ['#c78340','#e3a347','#f0bc5b','#f6d37c'], 41)
    fir()
    bankside()
    wildflower_patch()
    duckling()
    fawn()
    house('cottage','#c97b5c','#71958a')
    house('byre','#989383','#ac8062',True)
