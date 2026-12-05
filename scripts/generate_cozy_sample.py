"""Generate the original Hexhaven countryside sample pack (requires Pillow)."""

from __future__ import annotations

import json
import math
import random
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
PACK = ROOT / "assets" / "packs" / "cozy"
N = 256


def noise(seed: int, x: int, y: int) -> float:
    # Integer-periodic harmonics keep opposite texture edges continuous.
    a = math.sin(2 * math.pi * (3 * x + 2 * y) / N + seed)
    b = math.sin(2 * math.pi * (7 * x - 5 * y) / N + seed * 0.7)
    c = math.cos(2 * math.pi * (13 * x + 11 * y) / N + seed * 1.2)
    return 0.55 * a + 0.3 * b + 0.15 * c


def surface(color: tuple[int, int, int], seed: int, contrast: int) -> Image.Image:
    im = Image.new("RGB", (N, N))
    p = im.load()
    for y in range(N):
        for x in range(N):
            v = noise(seed, x, y) * contrast
            p[x, y] = tuple(max(0, min(255, round(channel + v))) for channel in color)
    return im


def wrap_dot(draw: ImageDraw.ImageDraw, x: int, y: int, r: int, color: tuple[int, int, int]) -> None:
    for dx in (-N, 0, N):
        for dy in (-N, 0, N):
            draw.ellipse((x-r+dx, y-r+dy, x+r+dx, y+r+dy), fill=color)


def wrap_line(draw: ImageDraw.ImageDraw, points: list[tuple[int, int]], color: tuple[int, int, int], width: int = 1) -> None:
    for dx in (-N, 0, N):
        for dy in (-N, 0, N):
            draw.line([(x+dx, y+dy) for x, y in points], fill=color, width=width)


def make_textures() -> None:
    out = PACK / "textures"
    out.mkdir(parents=True, exist_ok=True)
    specs = {
        "grass": ((159, 184, 119), 3, 9),
        "forest": ((93, 137, 97), 8, 10),
        "water": ((105, 170, 188), 11, 7),
        "village": ((199, 174, 131), 14, 8),
    }
    for name, (color, seed, contrast) in specs.items():
        im = surface(color, seed, contrast)
        draw = ImageDraw.Draw(im)
        rng = random.Random(seed)
        if name == "grass":
            for _ in range(260):
                x, y = rng.randrange(N), rng.randrange(N)
                wrap_line(draw, [(x-2,y+2),(x,y-2),(x+2,y+1)], rng.choice([(130,160,104),(187,202,145)]))
            for _ in range(18):
                wrap_dot(draw, rng.randrange(N), rng.randrange(N), 1, (242,223,162))
        elif name == "forest":
            for _ in range(170):
                x, y = rng.randrange(N), rng.randrange(N)
                wrap_line(draw, [(x-3,y),(x,y-2),(x+3,y)], rng.choice([(75,121,86),(123,160,107),(156,174,119)]), 2)
        elif name == "water":
            for row in range(16):
                for col in range(8):
                    x, y = col*32 + (16 if row%2 else 0), row*16 + 8
                    wrap_line(draw, [(x+i,y+round(2*math.sin(i*math.pi/16))) for i in range(23)], (160,205,211), 2)
        else:
            for _ in range(105):
                x, y = rng.randrange(N), rng.randrange(N)
                wrap_line(draw, [(x-2,y),(x+2,y-1)], rng.choice([(176,146,114),(221,196,154)]), 2)
            for _ in range(45):
                wrap_dot(draw, rng.randrange(N), rng.randrange(N), 1, (173,145,113))
        im.save(out / f"{name}.png", optimize=True)


class Model:
    def __init__(self) -> None:
        self.vertices: list[tuple[float, float, float]] = []
        self.faces: list[tuple[str, list[int]]] = []

    def add(self, vertices: list[tuple[float, float, float]], faces: list[list[int]], material: str) -> None:
        offset = len(self.vertices) + 1
        self.vertices.extend(vertices)
        self.faces.extend((material, [offset+i for i in face]) for face in faces)

    def box(self, w: float, h: float, d: float, y: float, material: str,
            center_x: float = 0, center_z: float = 0) -> None:
        x, z = w/2, d/2
        verts = [(center_x-x,y,center_z-z),(center_x+x,y,center_z-z),
                 (center_x+x,y,center_z+z),(center_x-x,y,center_z+z),
                 (center_x-x,y+h,center_z-z),(center_x+x,y+h,center_z-z),
                 (center_x+x,y+h,center_z+z),(center_x-x,y+h,center_z+z)]
        self.add(verts, [[0,3,2,1],[4,5,6,7],[0,1,5,4],[1,2,6,5],[2,3,7,6],[3,0,4,7]], material)

    def cone(self, radius: float, low: float, high: float, material: str, sides: int = 8) -> None:
        verts = [(radius*math.cos(2*math.pi*i/sides),low,radius*math.sin(2*math.pi*i/sides)) for i in range(sides)]
        verts.append((0,high,0))
        self.add(verts, [[i,(i+1)%sides,sides] for i in range(sides)] + [list(reversed(range(sides)))], material)

    def crown(self, radius: float, low: float, high: float, material: str, sides: int = 8) -> None:
        mid = (low+high)/2
        verts = [(radius*math.cos(2*math.pi*i/sides),mid,radius*math.sin(2*math.pi*i/sides)) for i in range(sides)]
        verts += [(0,high,0),(0,low,0)]
        self.add(verts, [[i,(i+1)%sides,sides] for i in range(sides)] +
                 [[(i+1)%sides,i,sides+1] for i in range(sides)], material)

    def save(self, name: str, materials: dict[str, tuple[float,float,float]]) -> None:
        out = PACK / "models"
        out.mkdir(parents=True, exist_ok=True)
        lines = [f"mtllib {name}.mtl", f"o {name}"]
        lines += [f"v {x:.5f} {y:.5f} {z:.5f}" for x,y,z in self.vertices]
        last = None
        for mat, face in self.faces:
            if mat != last:
                lines.append(f"usemtl {mat}")
                last = mat
            lines.append("f " + " ".join(map(str,face)))
        (out / f"{name}.obj").write_text("\n".join(lines)+"\n",encoding="utf-8")
        mtl = []
        for mat, rgb in materials.items():
            mtl += [f"newmtl {mat}","Ka 0.2 0.2 0.2",f"Kd {rgb[0]} {rgb[1]} {rgb[2]}","Ks 0.0 0.0 0.0","Ns 1.0",""]
        (out / f"{name}.mtl").write_text("\n".join(mtl),encoding="utf-8")


def make_models() -> None:
    round_tree = Model()
    round_tree.box(.055,.19,.055,0,"bark")
    round_tree.crown(.17,.12,.45,"leaf")
    round_tree.save("tree_round", {"bark":(.42,.31,.20),"leaf":(.32,.55,.33)})
    pine = Model()
    pine.box(.045,.21,.045,0,"bark")
    pine.cone(.17,.12,.36,"pine_dark")
    pine.cone(.13,.25,.49,"pine_light")
    pine.save("tree_pine", {"bark":(.39,.30,.22),"pine_dark":(.25,.43,.32),"pine_light":(.34,.53,.37)})
    house = Model()
    house.box(.34,.25,.30,0,"wall")
    house.box(.08,.14,.012,0,"door",center_z=.156)
    house.box(.012,.075,.075,.11,"window",center_x=.176)
    # Roof ridge runs along z; eaves sit just above the walls.
    house.add([(-.21,.25,-.19),(.21,.25,-.19),(.21,.25,.19),(-.21,.25,.19),(0,.43,-.19),(0,.43,.19)],
              [[0,1,4],[3,5,2],[0,4,5,3],[4,1,2,5]],"roof")
    house.save("cottage", {"wall":(.88,.79,.63),"roof":(.64,.35,.29),
                            "door":(.42,.29,.22),"window":(.58,.76,.76)})


def make_manifest() -> None:
    manifest = {"format_version":1,"id":"cozy","name":"温馨乡村样例","terrain":{}}
    for code,name,spec in [("G","grass",.06),("F","forest",.07),("W","water",.2),("V","village",.07)]:
        manifest["terrain"][code] = {"texture":f"textures/{name}.png","diffuse":[1.0,1.0,1.0],"specular":spec}
    (PACK / "manifest.json").write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")


def main() -> None:
    make_textures()
    make_models()
    make_manifest()


if __name__ == "__main__":
    main()
