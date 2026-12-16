"""Warm Valley landmark geometry. Distances are in tile circumradii, Y up."""
import json
import random
from math import cos, sin, pi, tau, sqrt

from build_valley import PACK, cluster, roof
from generate_cozy_sample import Mesh, arch, soft_volume, rounded_form

OAK = '#72422b'
BEAM = '#51372c'
PINE = '#bf8046'
GOLD = '#f8bc51'
CREAM = '#ffe6b5'
STONE = '#aa9682'
GLASS = '#345267'
TEAL = ['#254a48','#32706b','#418780','#519284','#6aa695']
CLAY = ['#8c3927','#b44829','#c8572f','#d76738','#ec8148']
SLATE = ['#384252','#455364','#54667b','#657d90','#798da0']


def turned(m, part, x, y, z, yaw=0, roll=0, pitch=0):
    """Apply local X, then Z, then vertical rotation, preserving face winding."""
    def transform(p):
        a,b,c = p
        b,c = b*cos(pitch)-c*sin(pitch), b*sin(pitch)+c*cos(pitch)
        a,b = a*cos(roll)-b*sin(roll), a*sin(roll)+b*cos(roll)
        return x+a*cos(yaw)-c*sin(yaw), y+b, z+a*sin(yaw)+c*cos(yaw)
    m.faces.extend(([transform(p) for p in face],tone) for face,tone in part.faces)


def box(m, x, y, z, w, h, d, colour, **angles):
    part = Mesh()
    part.block(0,-h/2,0,w,h,d,colour)
    turned(m,part,x,y,z,**angles)


def ring(m, x, z, profile, tone, sides=12):
    m.lathe(x,z,[(y,r,0,0) for y,r in profile],sides,4,[tone],irregular=0)


def hip(m, x, z, base, w, d, h, top, palette, rows=5):
    # Thin overlapping hip-roof courses, each with a shaded fascia.
    for i in range(rows):
        rings = []
        for t,dy,lip in ((i/rows,0,.006),(i/rows,.011,.006),((i+1)/rows,.011,0)):
            a = (w+(top-w)*t)/2+lip
            b = (d+(min(top,d*.28)-d)*t)/2+lip
            rings.append([(x+a*u,base+h*t+dy,z+b*v) for u,v in ((-1,-1),(1,-1),(1,1),(-1,1))])
        for j,(lo,hi) in enumerate(zip(rings,rings[1:])):
            for k in range(4):
                n=(k+1)%4
                m.faces.append(([lo[k],hi[k],hi[n],lo[n]],palette[1+(i+k)%4] if j else palette[0]))
    m.faces.append((rings[-1][::-1],palette[2]))


def opening(m,x,y,z,w,h,door=False,yaw=0):
    panel=Mesh()
    arch(panel,0,0,.006,w,h,.010,BEAM)
    arch(panel,0,.008,.010,w-.017,h-.018,.006,PINE if door else GLASS)
    panel.block(0,.006,.011,.007,h-.018,.004,OAK if door else CREAM)
    panel.block(0,h*.56,.011,w-.01,.007,.004,BEAM if door else CREAM)
    panel.block(0,0,.005,w+.012,.011,.021,STONE if door else CREAM)
    if door:
        for side in (-1,1):
            panel.block(.012*side,h*.39,.014,.007,.012,.006,GOLD)
    turned(m,panel,x,y,z,yaw)


def clock(m,x,y,z,r,yaw):
    dial=Mesh()
    for radius,depth,colour in [(r,.009,BEAM),(.9*r,.014,GOLD),(.79*r,.017,'#fff2ca')]:
        disc=Mesh()
        ring(disc,0,0,[(0,radius),(depth,radius)],colour,16)
        turned(dial,disc,0,0,0,pitch=pi/2)
    for k in range(12):
        a=k*pi/6
        box(dial,.67*r*sin(a),.67*r*cos(a),.019,.005,.011 if k%3==0 else .006,.004,OAK,roll=-a)
    for a,l in ((1.04,.47),(-.89,.65)):
        box(dial,.5*l*r*sin(a),.5*l*r*cos(a),.023,.009,l*r,.005,BEAM,roll=-a)
    turned(m,dial,x,y,z,yaw)


def town_hall():
    m=Mesh()
    # Paved apron with offset joints and a stepped limestone fountain.
    for i in range(6):
        for j in range(-3,4):
            if i>=4 and abs(j)==3: continue
            m.block(j*.121+(i%2)*.028,.001,.24+i*.083,.119,.008,.081,
                    ['#cdad8a','#e4c59d','#d9bb9b'][(i*2+j)%3])
    for y,r,h,colour in [(.009,.126,.019,STONE),(.028,.114,.021,CREAM),(.049,.094,.003,'#57afae'),
                         (.052,.024,.068,STONE),(.12,.058,.012,CREAM),(.132,.048,.003,'#74c5be')]:
        ring(m,0,.534,[(y,r),(y+h,r)],colour)
    ring(m,0,.534,[(.135,.013),(.17,.008),(.187,.002)],'#a9e5d2',7)
    for i in range(3):
        m.block(0,.01+i*.016,.272-i*.024,.28-.026*i,.016,.102,('#b8a18b',CREAM)[i%2])
    soft_volume(m,0,0,[(0,.846,.398,.03),(.061,.83,.38,.027)],STONE)
    m.block(0,.058,0,.8,.257,.36,'#efbf7a')
    for y in (.058,.185,.3):
        m.block(0,y,0,.827,.017,.384,CREAM)
    hip(m,0,0,.318,.91,.469,.179,.522,CLAY)
    for sign in (-1,1):
        for x in (.18,.318):
            for sill in (.083,.212):
                opening(m,sign*x,sill,.181,.072,.082)
                opening(m,sign*x,sill,-.181,.072,.082,yaw=pi)
        for z in (-.089,.089):
            opening(m,sign*.401,.086,z,.082,.157,yaw=-sign*pi/2)
        for x in (.125,.25,.382):
            m.block(sign*x,.06,.181,.018,.242,.02,CREAM)
        m.block(sign*.336,.395,-.082,.052,.133,.06,'#a14a32')
        m.block(sign*.336,.516,-.082,.066,.018,.074,CREAM)
    # Clock tower projects forward through the two roof slopes.
    m.block(0,.05,.115,.23,.536,.245,CREAM)
    for sign in (-1,1):
        m.block(sign*.098,.052,.241,.024,.345,.02,'#cc8456')
    opening(m,0,.057,.24,.14,.178,True)
    hip(m,0,.265,.238,.29,.12,.044,.125,TEAL,2)
    for sign in (-1,1):
        ring(m,sign*.104,.294,[(.047,.015),(.24,.015)],CREAM,8)
    for y in (.367,.579):
        m.block(0,y,.115,.26,.021,.272,'#d39152')
    for k in range(4):
        a=k*pi/2
        clock(m,-.122*sin(a),.482,.115+.124*cos(a),.092,a)
    hip(m,0,.115,.6,.32,.32,.132,.092,TEAL)
    ring(m,0,.115,[(.734,.04),(.764,.04),(.793,.014)],GOLD,8)
    ring(m,0,.115,[(.79,.008),(.897,.006)],BEAM,6)
    m.faces.append(([(0,.894,.115),(.119,.866,.105),(0,.84,.115)],'#cb4130'))
    return m


def mill():
    m=Mesh()
    m.block(0,0,0,.39,.114,.438,STONE)
    m.block(0,.111,0,.372,.221,.42,CREAM)
    for i in range(3):
        for j in range(5):
            m.block((j-2)*.074,.008+i*.034,.221,.071,.03,.009,['#ae9181','#ceb9a1','#94887a'][(i+j)%3])
    for y in (.102,.198,.314):
        m.block(0,y,0,.395,.019,.442,OAK)
    for sign in (-1,1):
        z=.21*sign
        m.faces.append(([(sign*-.186,.33,z),(sign*.186,.33,z),(0,.504,z)],PINE))
        for x in (-.175,-.055,.055,.175):
            m.block(x,.107,z,.015,.22,.022,BEAM)
        for x in (-.116,.116):
            opening(m,x,.23,z*1.01,.067,.071,yaw=0 if sign>0 else pi)
            box(m,x,.159,z,.014,.135,.018,OAK,roll=sign*x*7.5)
        for u in (-.123,.123):
            opening(m,.187*sign,.223,u,.071,.074,yaw=-sign*pi/2)
        for u in (-.196,0,.196):
            m.block(sign*.186,.115,u,.018,.21,.02,BEAM)
    opening(m,0,.011,.229,.112,.18,True)
    opening(m,0,.364,.212,.068,.081)
    roof(m,0,0,.225,.509,.332,.204,CLAY,6,9)
    m.block(.133,.381,-.114,.064,.22,.066,'#93533d')
    m.block(.133,.581,-.114,.077,.024,.082,CREAM)
    for i in range(2):
        ring(m,.116+i*.043,.26-i*.048,[(.002,.036),(.044,.043),(.079,.031),(.085,.02),(.097,.022)],
             '#d5a264' if i else '#edd0a1',8)
    # Bearing at (-.195,.148,0). The timber stub ends in the rotating hub.
    m.block(-.19,.102,0,.046,.088,.096,BEAM)
    shaft=Mesh()
    ring(shaft,0,0,[(0,.021),(.186,.021)],PINE,10)
    turned(m,shaft,-.192,.148,0,roll=pi/2)
    return m


def wheel():
    m=Mesh()
    hub=Mesh()
    ring(hub,0,0,[(-.078,.026),(-.048,.041),(.048,.041),(.073,.027)],OAK)
    ring(hub,0,0,[(-.084,.017),(-.078,.019)],GOLD,8)
    turned(m,hub,0,0,0,roll=-pi/2)
    # Two wooden hoops, open spoke bays and individual mill paddles.
    for i in range(16):
        a=i*tau/16
        segment=Mesh()
        for side in (-1,1):
            segment.block(side*.045,.144,0,.015,.021,.064,OAK if i%2 else '#99552d')
            if i%2==0:
                segment.block(side*.042,.024,0,.014,.124,.016,PINE)
                segment.block(side*.054,.15,0,.005,.009,.009,GOLD)
        segment.block(0,.161,0,.11,.022,.041,PINE if i%2 else '#d09654')
        turned(m,segment,0,0,0,pitch=a)
    return m


MODELS = {'town_hall':town_hall, 'watermill':mill, 'waterwheel':wheel}


def build():
    path=PACK/'manifest.json'
    manifest=json.loads(path.read_text(encoding='utf8'))
    for key,create in MODELS.items():
        mesh=create()
        mesh.save(key,pack=PACK)
        manifest['models']['landmark.'+key]='models/'+key+'.obj'
        print(key, sum(len(p)-2 for p,_ in mesh.faces), 'triangles')
    path.write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n',encoding='utf8')


if __name__=='__main__':
    build()
