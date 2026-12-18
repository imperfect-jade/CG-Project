import json
import math

from PIL import Image, ImageDraw

ICONS = ('terrain.G', 'terrain.F', 'terrain.W', 'terrain.V', 'quest.minimum',
         'quest.exact', 'quest.flag', 'state.match', 'state.boundary', 'state.open',
         'reward.score', 'reward.tiles', 'state.failed', 'score.contact', 'score.growth',
         'score.critical', 'reward.milestone', 'reward.quest')


def write_json(path, data):
    path.write_text(json.dumps(data, indent=2, ensure_ascii=False)+'\n', encoding='utf8')


def icon(slot, palette):
    """Draw in a 64-unit grid, then antialias into a transparent 64 px PNG."""
    scale = 4
    im = Image.new('RGBA', (64*scale,64*scale))
    d = ImageDraw.Draw(im)
    ink, cream, accent = palette
    def xy(points):
        return [(x*scale,y*scale) for x,y in points]
    def poly(points, color):
        d.polygon(xy(points),fill=color)
    def line(points, color, width):
        d.line(xy(points),fill=color,width=width*scale,joint='curve')
    def ellipse(box, color):
        d.ellipse(tuple(v*scale for v in box),fill=color)
    d.rounded_rectangle((4*scale,4*scale,60*scale,60*scale),radius=16*scale,fill=ink)
    d.rounded_rectangle((7*scale,7*scale,57*scale,57*scale),radius=14*scale,outline=accent,width=scale)
    if slot=='terrain.G':
        poly([(18,42),(16,27),(29,35),(32,18),(37,34),(49,25),(43,43)],cream)
    elif slot=='terrain.F':
        line([(32,31),(32,47)],cream,5)
        for box in [(16,24,34,39),(29,23,47,39),(22,15,42,34)]:
            ellipse(box,accent)
    elif slot=='terrain.W':
        for y in (24,34,43):
            line([(15,y),(22,y-3),(32,y+1),(42,y-3),(49,y)],cream,3)
    elif slot=='terrain.V':
        poly([(15,31),(32,17),(49,31)],accent)
        poly([(20,32),(44,32),(44,46),(20,46)],cream)
        poly([(29,36),(35,36),(35,46),(29,46)],ink)
    elif slot in ('quest.minimum','quest.exact'):
        if slot=='quest.minimum':
            line([(22,17),(42,26),(22,35)],cream,4)
        else:
            line([(21,26),(43,26)],cream,4)
        line([(21,42),(43,42)],cream,4)
    elif slot=='quest.flag':
        line([(22,17),(22,48)],cream,4)
        poly([(24,17),(47,20),(39,26),(47,32),(24,31)],accent)
    elif slot=='state.match':
        line([(16,32),(27,42),(48,20)],cream,5)
    elif slot=='state.boundary':
        line([(20,18),(20,46)],cream,4)
        line([(44,18),(44,46)],cream,4)
        line([(29,32),(35,32)],accent,4)
    elif slot=='state.open':
        line([(16,32),(45,32)],cream,4)
        line([(34,21),(46,32),(34,43)],cream,4)
    elif slot=='state.failed':
        line([(21,21),(43,43)],'#ffb5a6',5)
        line([(43,21),(21,43)],'#ffb5a6',5)
    elif slot=='score.contact':
        line([(14,26),(24,20),(31,25),(31,39),(24,44),(14,38),(14,26)],cream,3)
        line([(34,25),(41,20),(51,26),(51,38),(41,44),(34,39)],accent,3)
    elif slot=='score.growth':
        line([(19,44),(30,34),(38,36),(47,20)],cream,4)
        line([(36,21),(47,19),(48,30)],cream,3)
    elif slot=='score.critical':
        poly([(33,13),(19,35),(29,35),(25,50),(46,26),(34,28),(41,13)],cream)
    elif slot=='reward.milestone':
        poly([(15,45),(15,38),(25,38),(25,32),(35,32),(35,25),(47,25),(47,45)],cream)
        line([(38,22),(38,15),(46,17),(38,20)],accent,2)
    elif slot=='reward.quest':
        poly([(21,18),(44,18),(44,46),(21,46)],cream)
        line([(25,32),(30,38),(40,26)],ink,3)
        line([(27,18),(38,18)],accent,4)
    elif slot=='reward.score':
        poly([(32+(17 if i%2==0 else 8)*math.sin(i*math.pi/5),
               32-(17 if i%2==0 else 8)*math.cos(i*math.pi/5)) for i in range(10)],cream)
    else:
        for y,c in ((37,accent),(28,cream)):
            poly([(16,y-4),(31,y-12),(47,y-4),(47,y+5),(32,y+13),(16,y+5)],c)
    return im.resize((64,64),Image.Resampling.LANCZOS)
