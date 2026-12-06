"""Bake 16x16 BMP song-title glyphs from Noto Sans SC (OFL)."""
import sys
from pathlib import Path

from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

font_path = sys.argv[1]
font = ImageFont.truetype(font_path, 16)
glyphs = bytearray(65536 * 32)
for code in TTFont(font_path).getBestCmap():
    if code >= 65536:
        continue
    image = Image.new("1", (16, 16))
    ImageDraw.Draw(image).text((0, 13), chr(code), font=font, anchor="ls", fill=1)
    glyphs[32*code:32*(code+1)] = image.tobytes()
target = Path(__file__).resolve().parents[1] / "assets/fonts/title-glyphs.bin"
target.parent.mkdir(exist_ok=True)
target.write_bytes(glyphs)
