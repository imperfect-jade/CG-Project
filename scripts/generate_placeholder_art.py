"""Generate the self-authored, tileable Hexhaven test art pack.

Requires Pillow. Run from any directory with:
    py -3 scripts/generate_placeholder_art.py
"""

from __future__ import annotations

import json
import math
import random
from pathlib import Path

from PIL import Image, ImageDraw


SIZE = 256
ROOT = Path(__file__).resolve().parents[1] / "tests" / "fixtures" / "test_placeholder"
TEXTURES = ROOT / "textures"


def clamp(value: float) -> int:
    return max(0, min(255, round(value)))


def noise_grid(seed: int, cells: int = 16) -> list[list[float]]:
    rng = random.Random(seed)
    return [[rng.uniform(-1, 1) for _ in range(cells)] for _ in range(cells)]


def smooth_noise(grid: list[list[float]], x: int, y: int) -> float:
    cells = len(grid)
    gx, gy = x * cells / SIZE, y * cells / SIZE
    ix, iy = int(gx), int(gy)
    fx, fy = gx - ix, gy - iy
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a = grid[iy % cells][ix % cells] * (1 - fx) + grid[iy % cells][(ix + 1) % cells] * fx
    b = grid[(iy + 1) % cells][ix % cells] * (1 - fx) + grid[(iy + 1) % cells][(ix + 1) % cells] * fx
    return a * (1 - fy) + b * fy


def base(color: tuple[int, int, int], seed: int, strength: float = 12) -> Image.Image:
    coarse, fine = noise_grid(seed, 8), noise_grid(seed + 100, 32)
    image = Image.new("RGB", (SIZE, SIZE))
    pixels = image.load()
    for y in range(SIZE):
        for x in range(SIZE):
            n = smooth_noise(coarse, x, y) * 0.65 + smooth_noise(fine, x, y) * 0.35
            pixels[x, y] = tuple(clamp(channel + n * strength) for channel in color)
    return image


def wrapped_ellipse(draw: ImageDraw.ImageDraw, xy: tuple[int, int, int, int], fill: tuple[int, int, int]) -> None:
    for dx in (-SIZE, 0, SIZE):
        for dy in (-SIZE, 0, SIZE):
            draw.ellipse((xy[0] + dx, xy[1] + dy, xy[2] + dx, xy[3] + dy), fill=fill)


def wrapped_line(draw: ImageDraw.ImageDraw, points: list[tuple[int, int]], fill: tuple[int, int, int], width: int = 1) -> None:
    for dx in (-SIZE, 0, SIZE):
        for dy in (-SIZE, 0, SIZE):
            draw.line([(x + dx, y + dy) for x, y in points], fill=fill, width=width, joint="curve")


def grass() -> Image.Image:
    image = base((143, 174, 111), 11, 19)
    draw, rng = ImageDraw.Draw(image), random.Random(111)
    for _ in range(360):
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        tone = rng.choice([(112, 153, 91), (178, 195, 129), (205, 200, 141)])
        wrapped_line(draw, [(x - 2, y + 3), (x, y - 2), (x + 2, y + 2)], tone)
    for _ in range(24):
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        wrapped_ellipse(draw, (x - 2, y - 2, x + 2, y + 2), (244, 222, 168))
    return image


def forest() -> Image.Image:
    image = base((70, 113, 88), 22, 14)
    draw, rng = ImageDraw.Draw(image), random.Random(222)
    for _ in range(110):
        x, y, r = rng.randrange(SIZE), rng.randrange(SIZE), rng.randrange(3, 9)
        fill = rng.choice([(54, 96, 75), (93, 135, 92), (125, 157, 106)])
        wrapped_ellipse(draw, (x - r, y - r // 2, x + r, y + r // 2), fill)
        wrapped_line(draw, [(x - r // 2, y + 1), (x + r // 2, y - 1)], (45, 88, 70))
    return image


def water() -> Image.Image:
    image = base((91, 164, 180), 33, 11)
    draw = ImageDraw.Draw(image)
    # Periodic waves: each stroke is wrapped, including the ones crossing the image edge.
    for row in range(-1, 17):
        for col in range(-1, 10):
            x = col * 32 + (16 if row % 2 else 0)
            y = row * 16
            points = [(x + i, round(y + 2.5 * math.sin(i * math.pi / 16))) for i in range(25)]
            wrapped_line(draw, points, (148, 201, 207), 2)
            wrapped_line(draw, [(x + 8, y + 7), (x + 18, y + 7)], (65, 143, 164), 1)
    return image


def village() -> Image.Image:
    image = base((193, 146, 111), 44, 11)
    draw, rng = ImageDraw.Draw(image), random.Random(444)
    # Subtle warm stone pattern. Actual connecting roads remain scene geometry.
    for row in range(-1, 10):
        for col in range(-1, 10):
            x = col * 32 + (16 if row % 2 else 0)
            y = row * 32
            color = rng.choice([(212, 174, 132), (180, 129, 101), (202, 157, 119)])
            for dx in (-SIZE, 0, SIZE):
                for dy in (-SIZE, 0, SIZE):
                    draw.rounded_rectangle((x + 3 + dx, y + 3 + dy, x + 29 + dx, y + 28 + dy), radius=5, fill=color)
    for _ in range(70):
        x, y = rng.randrange(SIZE), rng.randrange(SIZE)
        wrapped_ellipse(draw, (x, y, x + 1, y + 1), (143, 105, 87))
    return image


def main() -> None:
    TEXTURES.mkdir(parents=True, exist_ok=True)
    for name, image in {"grass": grass(), "forest": forest(), "water": water(), "village": village()}.items():
        image.save(TEXTURES / f"{name}.png", optimize=True)

    manifest = {
        "format_version": 1,
        "id": "test_placeholder",
        "name": "测试占位美术",
        "terrain": {
            "G": {"texture": "textures/grass.png", "diffuse": [1.0, 1.0, 1.0], "specular": 0.08},
            "F": {"texture": "textures/forest.png", "diffuse": [1.0, 1.0, 1.0], "specular": 0.06},
            "W": {"texture": "textures/water.png", "diffuse": [1.0, 1.0, 1.0], "specular": 0.24},
            "V": {"texture": "textures/village.png", "diffuse": [1.0, 1.0, 1.0], "specular": 0.09},
        },
    }
    (ROOT / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
