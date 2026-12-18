"""Generate the Warm Valley geometry, icon set and manifest. PNG ground paintings are source assets."""
import json
import math
import random

from pathlib import Path

from art_icons import ICONS, icon, write_json
from art_mesh import Mesh, arch, cottage_window, fawn, rounded_form, soft_volume

PACK = Path(__file__).resolve().parents[1] / 'assets/packs/valley'
WOOD = '#805237'
BARK = ['#6c4834', '#896044', '#a67a54']


def cluster(mesh, x, y, z, radius, height, tones, rng):
    """Irregular crown or stone with darker lower facets and a sunlit cap."""
    sides = 7
    phase = rng.random()
    rim = []
    for i in range(sides):
        a = phase + i * math.tau / sides
        r = radius * rng.uniform(.83, 1.14)
        rim.append((r*math.cos(a), r*math.sin(a)))
    rings = []
    for level, size in [(-.87,.45), (-.19,1), (.48,.85), (.88,.38)]:
        rings.append([(x+dx*size, y+height*(level+rng.uniform(-.15,.15)), z+dz*size)
                      for dx,dz in rim])
    for band, (lo, hi) in enumerate(zip(rings,rings[1:])):
        for i in range(sides):
            j = (i+1)%sides
            mesh.faces.append(([lo[i],hi[i],hi[j],lo[j]], rng.choice(tones[band:band+2])))
    mesh.faces.extend([(rings[0],tones[0]), (rings[-1][::-1],tones[-1])])


def deciduous(gold):
    rng = random.Random(34 if gold else 40)
    mesh = Mesh()
    colors = (['#94512c','#bb7029','#df9c2d','#eab744','#f6cf62','#ffe69a'] if gold else
              ['#7b3526','#a74229','#ca542d','#e67635','#f09648','#ffb767'])
    mesh.lathe(0,0,[(0,.039,0,0),(.09,.026,-.011,0),(.24,.019,.013,0),
                    (.39,.009,-.02,.01)],8,8,BARK)
    for tier,count in enumerate([5,4,3,1]):
        for j in range(count):
            a = j*math.tau/count + tier*1.8 + rng.uniform(-.21,.21)
            length = [.129,.095,.066,.018][tier] * (.86 if gold else 1.04)
            x,z = length*math.cos(a),length*math.sin(a)
            y = .243 + tier*.072 + rng.uniform(-.019,.019) + (.035 if gold else 0)
            mesh.lathe(0,0,[(.083+tier*.047,.014,0,0),(y-.06,.009,x*.69,z*.69),
                            (y,.005,x,z)],5,j,BARK)
            radius = rng.uniform(.081,.112)
            shades = colors[0:4] if tier==0 else colors[1:5] if tier==1 else colors[2:]
            cluster(mesh,x,y,z,radius,.082,shades,rng)
            for side in (-1,1):
                angle = a+side*.82
                dx,dz = .069*math.cos(angle), .069*math.sin(angle)
                cluster(mesh,x+dx,y+.018,z+dz,.043,.036,shades,rng)
    mesh.save('linden' if gold else 'sugar_maple', PACK)


def spruce():
    mesh = Mesh()
    mesh.lathe(0,0,[(0,.026,0,0),(.54,.009,0,0)],7,6,BARK)
    tones = ['#254e49','#346558','#487e62','#61916a','#86ab76','#adc080']
    for row in range(5):
        y, r = .112 + row*.083, .17-row*.021
        for i in range(9):
            angle = i*math.tau/9 + row*1.44
            def point(radius, offset, height):
                return radius*math.cos(angle+offset), height, radius*math.sin(angle+offset)
            base = point(.012,0,y+.15)
            tip = point(r*(1+.08*math.sin(3*i+row)),0,y+.01*(i%3))
            left,right = [point(.69*r,offset,y+.025) for offset in (-.52,.52)]
            spine = point(.60*r,0,y+.081)
            mesh.faces.extend([([base,spine,left],tones[row+1]), ([base,right,spine],tones[row]),
                               ([left,spine,tip],tones[row]), ([spine,right,tip],tones[row+1]),
                               ([left,tip,right],tones[0]), ([left,right,base],tones[0])])
    mesh.save('spruce', PACK)


def roof(mesh, x, z, half, depth, eave, rise, palette, rows, columns):
    """Curved, overlapping shingle courses with exposed lip and ridge caps."""
    rng = random.Random(rows+columns)
    for sign in (-1,1):
        def vertex(t, along, lift):
            return x+sign*half*t, eave+rise*(1-t)*(1-.29*t)+lift, z+along
        # Timber backing closes the narrow joints between the shingles.
        for row in range(rows):
            start, stop = row/rows, (row+1)/rows
            backing = [vertex(start,-depth/2,-.006),vertex(start,depth/2,-.006),
                       vertex(stop,depth/2,-.006),vertex(stop,-depth/2,-.006)]
            mesh.faces.append((backing if sign>0 else backing[::-1],palette[0]))
        for row in range(rows):
            t0,t1 = row/rows,(row+1)/rows
            for col in range(columns):
                a = depth*(col/columns-.5)
                b = a+depth/columns
                high = .005+rng.uniform(0,.0015)
                top = [vertex(t0,a,0),vertex(t0,b,0),vertex(t1,b,high),
                       vertex(t1+.022,(a+b)/2,high),vertex(t1,a,high)]
                if sign<0:
                    top.reverse()
                mesh.faces.append((top,rng.choice(palette)))
                for u,v in [(a,(a+b)/2),((a+b)/2,b)]:
                    edge = [vertex(t1 if k in (a,b) else t1+.022,k,high) for k in (u,v)]
                    lip = edge + [(px,py-.009,pz) for px,py,pz in reversed(edge)]
                    mesh.faces.append((lip if sign>0 else lip[::-1],palette[0]))
            for end in (-depth/2,depth/2):
                mesh.faces.append(([vertex(t0,end,.001),vertex(t1,end,.005),
                                    vertex(t1,end,-.014),vertex(t0,end,-.014)],WOOD))
    for i in range(columns):
        mesh.block(x,eave+rise-.008,z+depth*((i+.5)/columns-.5),
                   half*.14,.020,depth/columns*.99,palette[(i%2)+1])


def dwelling(farm):
    mesh = Mesh()
    wall = '#f1d8ad' if not farm else '#e0bf91'
    shutter = '#3f7970' if not farm else '#985539'
    tiles = (['#474951','#586471','#67757a','#778083','#8b8b87'] if farm else
             ['#853d2a','#ae4c31','#c7603c','#d47143','#d8824d'])
    w,d,h = (.348,.32,.163) if farm else (.318,.29,.19)
    front = d/2
    rise = .138 if farm else .169
    soft_volume(mesh,0,0,[(0,w+.016,d+.016,.019),(.034,w+.012,d+.012,.018)],'#988575')
    soft_volume(mesh,0,0,[(.028,w,d,.017),(h,w-.002,d-.002,.017)],wall)
    # A plaster gable beneath the curved eaves, with dark oak edging.
    for sign in (-1,1):
        end = sign*(front-.002)
        gable = [(-w/2,h-.004,end),(w/2,h-.004,end),(w/2,h+.012,end),
                 (0,h+rise-.004,end),(-w/2,h+.012,end)]
        mesh.faces.append((gable if sign>0 else gable[::-1],wall))
        mesh.block(0,h-.019,end,w,.018,.016,WOOD)
        for side in (-1,1):
            mesh.block(side*(w/2-.015),.031,end,.016,h-.033,.016,WOOD)
            mesh.block(side*(w/2-.004),h-.029,0,.016,.020,d,WOOD)
        mesh.block(0,h-.002,end,.012,rise-.014,.01,WOOD)
        for offset in (-.072,.055):
            sx=sign*(w/2+.003)
            mesh.block(sx,.068,offset,.012,.075,.066,WOOD)
            mesh.block(sx+sign*.006,.075,offset,.008,.061,.053,'#f9cd81')
            mesh.block(sx+sign*.011,.076,offset,.004,.058,.006,WOOD)
            mesh.block(sx+sign*.011,.105,offset,.004,.006,.054,WOOD)
    roof(mesh,0,0,w/2+.037,d+.062,h,rise,tiles,7,10)
    # Round attic window under a small projecting hood.
    arch(mesh,0,h+.009,front+.009,.063,.074,.013,WOOD)
    arch(mesh,0,h+.016,front+.012,.046,.058,.006,'#ffd993')
    mesh.block(0,h+.016,front+.014,.006,.056,.005,WOOD)
    roof(mesh,0,front+.016,.055,.062,h+.068,.032,tiles,2,3)
    arch(mesh,-.061,.019,front+.008,.088,.141,.014,WOOD)
    arch(mesh,-.061,.022,front+.010,.071,.127,.006,shutter)
    for x in (-.08,-.061,-.042):
        mesh.block(x,.024,front+.011,.003,.098,.003,WOOD)
    mesh.block(-.039,.067,front+.014,.008,.008,.005,'#edbd63')
    cottage_window(mesh,.067,front+.004,.059,.077,shutter)
    for step in range(2):
        mesh.block(-.061,.012*step,front+.021-step*.01,.126-.015*step,.012,.05,'#c5af91')
    mesh.block(0,.073,-front,.066,.069,.009,WOOD)
    mesh.block(0,.079,-front-.006,.053,.056,.005,'#efbc70')
    mesh.block(0,.079,-front-.010,.005,.056,.004,WOOD)
    for i in range(5):
        mesh.block(-.091,.261+.024*i,-.077,.051,.024,.05,'#a2573c' if i%2 else '#bb7352')
    mesh.block(-.091,.381,-.077,.065,.016,.064,'#865743')
    mesh.block(-.091,.398,-.077,.04,.002,.039,'#513f39')
    if farm:
        roof(mesh,-.21,0,.065,.248,.107,.047,tiles,3,6)
        for z in (-.093,.093):
            mesh.block(-.255,0,z,.016,.109,.016,WOOD)
        for i in range(4):
            mesh.block(-.209,i*.019,0,.062,.018,.174,'#b47e47' if i%2 else '#906539')
    mesh.save('slate_grange' if farm else 'rose_cottage',PACK)


def duck():
    mesh = Mesh()
    rounded_form(mesh,(0,.042,0),(.098,.045,.059),'#ce9148')
    rounded_form(mesh,(-.082,.061,0),(.038,.018,.032),'#795536',tilt=-.45,sides=7)
    rounded_form(mesh,(.056,.096,0),(.056,.054,.052),'#ffce6d')
    rounded_form(mesh,(.114,.087,0),(.034,.012,.023),'#dd7938',sides=8)
    for sign in (-1,1):
        rounded_form(mesh,(-.019,.059,sign*.045),(.064,.028,.017),'#93603a',tilt=-.18,sides=8)
        rounded_form(mesh,(-.024,.07,sign*.055),(.036,.008,.009),'#f6c269',tilt=-.17,sides=6)
        rounded_form(mesh,(.043,.11,sign*.046),(.035,.008,.006),'#70472e',tilt=.19,sides=6)
        rounded_form(mesh,(.077,.108,sign*.047),(.009,.009,.006),'#392c25',sides=6)
    mesh.save('mallard', PACK)


def bank():
    rng = random.Random(56)
    stones = Mesh()
    for x,z,r in [(0,0,.069),(-.055,.032,.048),(.065,.02,.038),(.04,-.046,.027)]:
        cluster(stones,x,r*.49,z,r,r*.55,['#61584f','#877f6e','#afa28a','#c2b7a1'],rng)
        cluster(stones,x-.01,r*.95,z,r*.64,r*.16,['#58603a','#707b42','#8a9855','#a0ac62'],rng)
    stones.save('moss_rocks',PACK)
    reed = Mesh()
    for i in range(17):
        a = i*2.4
        x,z = .042*math.cos(a),.042*math.sin(a)
        h = rng.uniform(.075,.167)
        reed.lathe(x,z,[(0,.005,0,0),(h*.58,.005,x*.32,z*.32),
                        (h,.001,x*.96,z*.96)],4,i,['#627942','#9aab57'])
        if i%4==0:
            reed.lathe(x,z,[(h*.82,.008,x*.68,z*.68),(h+.022,.007,x,z)],
                       6,i,['#985537','#b47744'])
    reed.save('cattails',PACK)


def flowers(meadow):
    mesh = Mesh()
    rng = random.Random(64 if meadow else 7)
    palette = ['#fcf1cb','#ffca46','#fff4d4'] if meadow else ['#e95743','#ff9460','#ac87dc','#ffe171']
    for i in range(8):
        angle = 2.4*i
        x,z = math.cos(angle)*.029*math.sqrt(i), math.sin(angle)*.024*math.sqrt(i)
        h = rng.uniform(.046,.083) * (.8 if meadow else 1.1)
        mesh.lathe(x,z,[(0,.0028,0,0),(h,.0015,0,0)],4,i,['#61833c'])
        for k in range(3):
            a = angle+k*math.tau/3
            dx,dz = math.cos(a)*.033,math.sin(a)*.033
            mesh.faces.append(([(x,h*.21,z),(x+dx*.6-dz*.3,h*.48,z+dz*.6+dx*.3),
                                (x+dx,h*.69,z+dz),(x+dx*.6+dz*.3,h*.48,z+dz*.6-dx*.3)],'#709440'))
        radius = .018 if meadow else .027
        for k in range(6):
            a = k*math.pi/3+angle
            rim = [(x+radius*r*math.cos(a+b),h+lift,z+radius*r*math.sin(a+b))
                   for r,b,lift in [(0,0,0),(.83,.5,.004),(1,.14,.009),(.89,-.39,.006)]]
            mesh.faces.append((rim,palette[i%len(palette)]))
        mesh.lathe(x,z,[(h,.007,0,0),(h+.008,.005,0,0)],5,i,['#cd851e' if meadow else '#ffe385'])
    mesh.save('camomile' if meadow else 'poppies',PACK)


def build():
    for folder in ('models','ui'):
        (PACK/folder).mkdir(parents=True,exist_ok=True)
    deciduous(False)
    deciduous(True)
    spruce()
    dwelling(False)
    dwelling(True)
    flowers(False)
    flowers(True)
    bank()
    duck()
    fawn(PACK)
    manifest = json.loads((PACK/'manifest.json').read_text(encoding='utf8'))
    manifest.update(id='valley',name='溪谷 · 暖秋')
    names = {'tree.broadleaf':'sugar_maple', 'tree.broadleaf_alt':'linden','tree.conifer':'spruce',
             'building.cottage':'rose_cottage', 'building.farmhouse':'slate_grange',
             'shore.stones':'moss_rocks','shore.reeds':'cattails','ground.flowers':'camomile',
             'ground.wildflowers':'poppies','animal.duckling':'mallard','animal.fawn':'fawn'}
    manifest['models'].update({key:f'models/{name}.obj' for key,name in names.items()})
    manifest['terrain']['W']['specular'] = .13
    for key in ICONS:
        icon(key,('#374f45','#fff1ce','#eda45d')).save(PACK/manifest['ui'][key])
    write_json(PACK/'manifest.json',manifest)
    from build_landmarks import build as build_landmarks
    build_landmarks()


if __name__=='__main__':
    build()
