"""Warm Valley landmark geometry. Distances are in tile circumradii, Y up."""
import json
import random
from math import cos, sin, pi, tau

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



ROCK = ['#73675f','#978574','#b5a590','#dac4a3']
MOSS = ['#56603a','#78863f','#94a34c','#bcc568']
MAPLE = ['#ad4121','#d95b23','#f7852b','#ffb44b']


def treehouse():
    m=Mesh()
    rng=random.Random(55)
    ring(m,-.05,-.05,[(0,.183),(.08,.133),(.265,.092),(.44,.123)],OAK,9)
    for i in range(7):
        a=i*tau/7
        rounded_form(m,(-.05+.117*cos(a),.039,-.05+.117*sin(a)),(.16,.047,.042),
                     '#865133',tilt=-.25,yaw=a,sides=6)
    # Forks hug the outside of the deck, with most of the canopy behind it.
    for x,z,h in [(-.334,-.126,.633),(.242,-.279,.58),(-.105,-.304,.745)]:
        limb=Mesh()
        limb.lathe(0,0,[(.124,.068,-.05,-.05),(.316,.061,x*.83,z*.83),
                        (h,.051,x,z)],8,8,[OAK,'#995f34'],irregular=.05)
        turned(m,limb,0,0,0)
        for i in range(11):
            a=i*2.4
            r=.127 if i<6 else .071
            cx,cz=x+cos(a)*r,z+sin(a)*r
            cy=h+.044*(i//3)+rng.uniform(-.032,.032)
            tones=MAPLE if i<7 else ['#be6126','#ed8d22','#ffbd39','#ffdc5e']
            cluster(m,cx,cy,cz,rng.uniform(.092,.127),.092,tones,rng)
            cluster(m,cx+cos(a)*.089,cy+.009,cz+sin(a)*.089,.054,.051,tones,rng)
    for i in range(10):
        z=(i-4.5)*.06
        m.block(.045,.314,z,.72-.042*max(abs(i-4.5)-2,0),.031,.058,
                [PINE,'#db9f5a','#b47842'][i%3])
    for x in (-.132,.217):
        m.block(x,.277,0,.038,.039,.545,BEAM)
    for x in (-.269,-.181,.097,.225,.349):
        m.block(x,.34,.274,.018,.109,.018,OAK)
    for x,w in [(-.225,.105),(.224,.267)]:
        m.block(x,.431,.274,w,.02,.023,PINE)
    for x in (-.154,.068):
        box(m,x,.187,.367,.024,.426,.023,OAK,pitch=-.426)
    for i in range(7):
        m.block(-.043,.028+i*.048,.431-i*.022,.242,.016,.02,PINE)
    m.block(.079,.345,-.032,.363,.192,.293,'#f1bd70')
    for i in range(5):
        m.block(.079,.357+i*.036,-.033,.365,.006,.301,'#ab5f2e')
    for side in (-1,1):
        z=-.032+side*.147
        m.faces.append(([(.079-.181*side,.535,z),(.079+.181*side,.535,z),(.079,.663,z)],PINE))
        for x in (-.094,.252):
            m.block(x,.343,z,.026,.197,.029,OAK)
        opening(m,.079+.182*side,.38,-.031,.09,.108,yaw=-side*pi/2)
    opening(m,-.01,.346,.12,.095,.172,True)
    opening(m,.157,.389,.12,.081,.097)
    roof(m,.079,-.032,.214,.371,.533,.163,TEAL,5,6)
    return m


def lighthouse():
    m=Mesh()
    rng=random.Random(27)
    # Low tide rocks around a raised stone sill.
    for i in range(16):
        a=tau*i/16
        r=rng.uniform(.043,.091)
        cluster(m,.192*cos(a),.018,.192*sin(a),r,r*.71,ROCK,rng)
    ring(m,0,0,[(0,.199),(.049,.184),(.07,.181)],STONE)
    for i in range(5):
        ring(m,0,0,[(.068+.108*j,.149-.012*j) for j in (i,i+1)],
             '#e44c30' if i%2 else '#fff1d3',16)
    opening(m,0,.055,.142,.099,.155,True)
    for i in range(4):
        a=i*pi/2
        opening(m,-.103*sin(a),.506,.103*cos(a),.046,.081,yaw=a)
    for y,r,h,col in [(.603,.135,.026,BEAM),(.629,.151,.018,SLATE[2]),(.647,.085,.147,'#ffcf56'),
                      (.794,.117,.016,OAK)]:
        ring(m,0,0,[(y,r),(y+h,r)],col,16)
    for i in range(12):
        a=i*tau/12
        x,z=cos(a),sin(a)
        m.block(.137*x,.643,.137*z,.007,.078,.007,BEAM)
        box(m,.133*x,.72,.133*z,.008,.01,.076,BEAM,yaw=a)
        if i%2==0:
            m.block(.084*x,.647,.084*z,.013,.152,.013,OAK)
            box(m,.083*z,.755,-.083*x,.044,.016,.006,'#fff5ae',yaw=a)
    ring(m,0,0,[(.81,.136),(.842,.109),(.89,.041),(.895,.006)],'#cf3f2a',16)
    ring(m,0,0,[(.882,.015),(.937,.006)],GOLD,8)
    return m


def castle():
    m=Mesh()
    rng=random.Random(81)
    soft_volume(m,0,0,[(0,.906,.85,.148),(.056,.823,.763,.131),(.099,.735,.676,.086)],STONE)
    soft_volume(m,0,0,[(.088,.782,.71,.08),(.112,.742,.67,.08)],MOSS[2])
    for i in range(18):
        a=tau*i/18
        cluster(m,.402*cos(a),.03,.363*sin(a),.067,.05,ROCK,rng)
    for i in range(4):
        side=Mesh()
        side.block(0,.11,.241,.512,.146,.055,'#dfbb8d')
        side.block(0,.234,.242,.518,.032,.064,CREAM)
        for j in range(-3,4):
            side.block(.067*j,.266,.24,.041,.043,.048,'#f0ce9e')
        if i==0:
            side.block(0,.111,.259,.206,.209,.098,CREAM)
            opening(side,0,.111,.31,.128,.182,True)
            for j in range(6):
                side.block(0,.095-.019*j,.327+j*.034,.152,.02,.04,ROCK[2])
        turned(m,side,0,0,0,i*pi/2)
    for x,z,y,r in [(-.248,.236,.38,.083),(.248,.236,.38,.083),
                    (-.248,-.232,.444,.088),(.248,-.232,.444,.088),(-.066,-.08,.644,.129)]:
        ring(m,x,z,[(.103,r*1.11),(.172,r),(y-.067,r),(y-.043,r*1.15),(y,r*1.15)],'#ffe0ab')
        ring(m,x,z,[(y-.069,r*1.05),(y-.055,r*1.12)],PINE)
        for i in range(4):
            a=i*pi/2
            box(m,x+r*cos(a),y-.109,z+r*sin(a),.009,.053,.018,BEAM,yaw=a)
        for i in range(4):
            ring(m,x,z,[(y+i*r*.452,r*(1.37-.31*i)),(y+(i+1)*r*.452,r*(1.01-.31*i))],TEAL[i+1])
        ring(m,x,z,[(y+1.74*r,.009),(y+1.84*r,.014),(y+1.94*r,.003)],GOLD,7)
    m.block(.066,.11,-.007,.239,.327,.273,'#f3ce9b')
    for x in (.014,.119):
        opening(m,x,.312,.131,.05,.087)
    hip(m,.066,-.007,.437,.301,.33,.128,.112,CLAY)
    m.block(-.066,.875,-.08,.009,.143,.009,BEAM)
    m.faces.append(([(-.066,1.014,-.08),(.102,.981,-.083),(-.066,.935,-.08)],'#d0361e'))
    return m


def church():
    m=Mesh()
    rng=random.Random(717)
    m.block(0,0,0,.418,.043,.677,STONE)
    m.block(0,.04,0,.36,.245,.638,'#fff0ca')
    for side in (-1,1):
        z=side*.319
        m.faces.append(([(-.18*side,.281,z),(.18*side,.281,z),(0,.447,z)],CREAM))
        for i in range(4):
            t=-.234+i*.156
            opening(m,side*.181,.08,t,.074,.153,yaw=-side*pi/2)
            m.block(side*.184,.014,t-.074,.058,.241,.03,'#dfa66e')
    roof(m,0,0,.223,.713,.285,.227,CLAY,7,10)
    m.block(0,.013,.287,.211,.487,.195,CREAM)
    opening(m,0,.014,.386,.116,.181,True)
    for i in range(3):
        m.block(0,.001,.404+i*.03,.163,.018-i*.005,.041,STONE)
    # Radial rose window and paired belfry lights.
    for r,z,c in [(.066,.386,OAK),(.056,.393,'#327977')]:
        part=Mesh()
        ring(part,0,0,[(0,r),(.009,r)],c)
        turned(m,part,0,.309,z,pitch=pi/2)
    for i in range(4):
        box(m,0,.309,.403,.108,.008,.006,GOLD,roll=i*pi/4)
    for y in (.426,.594):
        m.block(0,y,.287,.249,.024,.227,PINE)
    m.block(0,.447,.287,.204,.151,.194,CREAM)
    for i in range(4):
        side=Mesh()
        for x in (-.044,.044):
            opening(side,x,.458,.102,.058,.111)
        turned(m,side,0,0,.287,i*pi/2)
    hip(m,0,.287,.611,.298,.291,.328,.016,SLATE,7)
    m.block(0,.945,.287,.015,.132,.016,GOLD)
    m.block(0,1.023,.287,.091,.016,.016,GOLD)
    for j in range(8):
        cluster(m,.516,.035,-.323+.084*j,.063,.069,MOSS,rng)
    for i in range(2):
        for j in range(5):
            m.block(.334+i*.076,.002,-.273+j*.121,.069,.009,.111,'#e3c49c')
    return m



def tent(palette):
    m=Mesh()
    for side in (-1,1):
        for i in range(5):
            z=.388*(i/5-.5)
            panel=[(0,.297,z),(.207*side,.013,z),(.207*side,.013,z+.078),(0,.297,z+.078)]
            m.faces.append((panel if side<0 else panel[::-1],palette[i%len(palette)]))
        for z in (-.197,.197):
            box(m,.083*side,.169,z,.015,.389,.018,OAK,roll=side*.534)
            box(m,.14*side,.157,z,.005,.431,.006,CREAM,roll=side*.7)
            m.block(.272*side,0,z,.016,.039,.017,BEAM)
        m.faces.append(([(.082*side,.011,.198),(.202*side,.011,.198),(0,.292,.198)],
                        palette[0]))
        m.faces.append(([(.082*side,.011,.199),(.132*side,.011,.203),(0,.282,.199)],CREAM))
    m.block(0,.29,0,.019,.017,.436,OAK)
    m.faces.append(([(-.205,.01,-.19),(.205,.01,-.19),(0,.295,-.19)],palette[1]))
    m.faces.append(([(-.16,.01,.108),(.16,.01,.108),(0,.286,.108)],BEAM))
    m.block(0,.004,.133,.324,.009,.251,'#c3663c')
    return m


def camp():
    m=Mesh()
    rng=random.Random(133)
    turned(m,tent(['#dc722c','#f7a744','#ffbc56']),-.291,0,-.138,-.46)
    turned(m,tent(['#24665d','#489687','#61afa0']),.267,0,-.202,.565)
    for i in range(11):
        a=tau*i/11
        cluster(m,.14*cos(a),.02,.212+.14*sin(a),.042,.032,ROCK,rng)
    for i in range(3):
        box(m,0,.028+i*.017,.212,.221,.038,.032,BEAM,yaw=i*pi/3)
    for i in range(7):
        a=tau*i/7
        m.lathe(0,.212,[(.048,.045,0,0),(.096,.043,.047*cos(a),.047*sin(a)),
                        (.146+.064*(i%3)/2,.004,.069*cos(a),.072*sin(a))],6,i,
                ['#ff4e19','#ff9518','#ffcf32'])
    ring(m,0,.213,[(.091,.071),(.177,.056),(.266,.004)],'#fff277',7)
    for x,z in [(-.304,.224),(.313,.182),(.201,.438),(-.181,.475)]:
        ring(m,x,z,[(0,.063),(.112,.053)],OAK,8)
        ring(m,x,z,[(.112,.051),(.118,.051)],'#edbd79',8)
        ring(m,x,z,[(.118,.028),(.12,.028)],PINE,8)
    for i in range(4):
        log=Mesh()
        ring(log,0,0,[(-.103,.032),(.103,.032)],OAK,7)
        ring(log,0,0,[(-.106,.023),(.106,.023)],PINE,7)
        turned(m,log,-.463,.032+(i//2)*.059,.263+(i%2)*.066,roll=-.41,pitch=1.57)
    return m


def bear_den():
    m=Mesh()
    rng=random.Random(19)
    for x,z,r,h in [(-.221,-.038,.196,.255),(.206,-.037,.213,.237),
                    (0,-.156,.298,.358),(-.046,-.031,.231,.332)]:
        cluster(m,x,.086,z,r,h,ROCK,rng)
        cluster(m,x,.104+h*.77,z,r*.87,.069,MOSS,rng)
    arch(m,0,.001,.171,.395,.324,.053,'#392821')
    for i in range(11):
        a=i*pi/10
        x=.212*cos(a)
        y=.066+.271*sin(a)
        cluster(m,x,y,.178,.089,.091,ROCK,rng)
        if i%3==0:
            cluster(m,x,y+.057,.158,.071,.049,MOSS,rng)
    # Short rounded ears, golden muzzle, dark socks and a pale crescent.
    bear=Mesh()
    fur='#914422'
    dark='#4a2921'
    def oval(x,y,z,w,h,d,c,tilt=0):
        rounded_form(bear,(x,y,z),(w,h,d),c,tilt=tilt,sides=9)
    oval(0,.144,0,.128,.142,.117,fur)
    oval(0,.159,.081,.082,.093,.047,'#d38140')
    for side in (-1,1):
        oval(side*.072,.051,.031,.059,.064,.078,dark)
        oval(side*.127,.158,.032,.044,.085,.042,'#743721',.34*side)
        oval(side*.093,.347,.012,.044,.044,.037,dark)
        oval(side*.095,.352,.04,.027,.025,.016,'#dc975f')
    oval(0,.281,.036,.149,.119,.13,fur)
    for side in (-1,1):
        oval(side*.057,.304,.153,.013,.016,.012,'#251f18')
        oval(side*.054,.31,.163,.004,.004,.004,CREAM)
    oval(0,.261,.154,.067,.048,.052,'#f2bb76')
    oval(0,.282,.2,.03,.019,.017,'#2f2523')
    turned(m,bear,.167,.011,.457,-.26)
    for x,z,h in [(-.33,.226,.062),(-.302,.294,.105),(-.239,.317,.052),(.355,.167,.072)]:
        ring(m,x,z,[(0,.016),(h,.011)],CREAM,6)
        ring(m,x,z,[(h-.012,.041),(h+.015,.03),(h+.024,.012)],'#e34221',9)
        for j in range(3):
            ring(m,x+.018*cos(2*j),z+.018*sin(2*j),[(h+.018,.007),(h+.023,.004)],CREAM,6)
    return m


MODELS = {'town_hall':town_hall, 'watermill':mill, 'waterwheel':wheel,
          'treehouse':treehouse, 'lighthouse':lighthouse, 'castle':castle,
          'church':church, 'camp':camp, 'bear_den':bear_den}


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
