"""Build the interchangeable shoreline props. Water and gravel PNGs are source art."""
import json
from math import cos, sin, tau
from pathlib import Path

from generate_cozy_sample import Mesh

PACKS = Path(__file__).resolve().parents[1] / 'assets/packs'
# Shadow, new growth, leaf edge, petal base, petal tip, wet stone, dry stone.
PALETTES = {
    'cozy': ('#546d49','#90a451','#c6c75e','#ee865f','#fff2ba','#8b7766','#dbb894'),
    'orchard': ('#397365','#78ae72','#b3d970','#db779a','#ffecf0','#807579','#d1b8ac'),
    'valley': ('#396858','#749844','#c3c959','#efa73d','#fff8de','#726963','#cbb99e'),
}


def point(x, y, z, angle, length, width=0):
    return (x+length*cos(angle)-width*sin(angle), y, z+length*sin(angle)+width*cos(angle))


def bloom(mesh, x, y, z, scale, palette):
    # Two overlapping rings of cupped petals, separated from the floating leaves.
    for n, reach, height, shift in ((8,.033,.013,0), (5,.019,.023,.35)):
        for i in range(n):
            a = shift+i*tau/n
            base = (x,y,z)
            left, right = [point(x,y+.006*scale,z,a,reach*.58*scale,w*scale)
                           for w in (.008,-.008)]
            tip = point(x,y+height*scale,z,a,reach*scale)
            mesh.faces.extend([([base,left,right],palette[3]), ([right,left,tip],palette[4])])
    mesh.lathe(x,z,[(y+.008*scale,.008*scale,0,0),(y+.022*scale,.006*scale,0,0)],
               6,4,['#ffcf51'])


def lilies(palette):
    mesh = Mesh()
    for j,(x,z,r,yaw) in enumerate(((-.039,.012,.057,.3),(.052,-.022,.039,2),(.021,.052,.03,4.4))):
        y = .004+j*.001
        # Stop short of one full circle to leave the V-shaped cleft in each pad.
        arc = [point(x,y+.002*(i%3==0),z,yaw+i*.48,r) for i in range(13)]
        for i,(a,b) in enumerate(zip(arc,arc[1:])):
            mesh.faces.append(([(x,y,z),b,a],palette[0 if (i+j)%5==0 else 1]))
            mesh.faces.append(([a,b,(b[0],.001,b[2]),(a[0],.001,a[2])],palette[0]))
    bloom(mesh,-.045,.009,.011,1.14,palette)
    return mesh


def fan(mesh, x, z, length, count, palette):
    for i in range(count):
        a = i*2.4
        reach = length*(.24+.17*(i%4))
        h = length*(.97-.12*(i%4))
        # Fold each leaf along its raised midrib.
        base = point(x,-.003,z,a,reach*.18)
        left, right = [point(x,h*.68,z,a,reach*.45,w*length) for w in (.053,-.053)]
        ridge = point(x,h*.78,z,a,reach*.39)
        tip = point(x,h,z,a,reach)
        mesh.faces.extend([([base,left,ridge],palette[0]), ([base,ridge,right],palette[1]),
                           ([ridge,left,tip],palette[1]), ([right,ridge,tip],palette[2])])


def sedge(palette):
    mesh = Mesh()
    fan(mesh,-.024,0,.119,12,palette)
    fan(mesh,.037,.023,.077,8,palette)
    for i,(x,z,h) in enumerate(((.008,-.019,.13),(-.043,.017,.092))):
        mesh.lathe(x,z,[(0,.003,0,0),(h,.002,.008,0)],4,i,[palette[0]])
        bloom(mesh,x+.008,h,z,.58-.13*i,palette)
    return mesh


def pebbles(palette):
    mesh = Mesh()
    for i,(x,z,r) in enumerate(((-.076,.025,.021),(-.031,.005,.033),(.026,-.02,.026),
                                (.074,.008,.019),(.048,.041,.012),(-.019,.051,.013))):
        rings = [[point(x,y*r,z,.61*i+j*tau/7,r*k,r*.12*sin(j+i)) for j in range(7)]
                 for y,k in ((-.11,.99),(.44,.85),(.63,.48))]
        mesh.hull(rings,[palette[5],palette[6],'#ad9a83'])
        mesh.faces[-1] = (mesh.faces[-1][0],palette[6])
    fan(mesh,-.022,-.041,.073,7,palette)
    return mesh


def build():
    for theme,palette in PALETTES.items():
        root = PACKS/theme
        path = root/'manifest.json'
        manifest = json.loads(path.read_text(encoding='utf8'))
        manifest['terrain']['W']['bank'] = 'textures/bank.png'
        for key,create in [('lilies',lilies),('sedge',sedge),('pebbles',pebbles)]:
            create(palette).save(key,pack=root)
            manifest['models']['shore.'+key] = 'models/'+key+'.obj'
        path.write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n',encoding='utf8')


if __name__ == '__main__':
    build()
