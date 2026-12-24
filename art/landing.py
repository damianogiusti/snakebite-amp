import json, re, sys
sys.path.insert(0, 'art')
from pam import load
from PIL import Image, ImageDraw
src, out = sys.argv[1:]
for name, quality in (('cloth', 62), ('gold', 72), ('black', 72)):
    load(f'{src}/{name}.pam').convert('RGB').save(f'{out}/{name}.webp', quality=quality, method=6)
turns = [load(f'{src}/turn{i}.pam') for i in range(6)]
SIZE = 280
strip = Image.new('RGBA', (SIZE * 6, SIZE))
for i, turn in enumerate(turns): strip.paste(turn.resize((SIZE, SIZE), Image.LANCZOS), (SIZE * i, 0))
strip.save(f'{out}/knob.webp', quality=86, method=6)
OVER = 4  # the ink is drawn larger, then reduced
for name, word in json.load(open(f'{src}/tape-words.json')).items():
    tape = load(f'{src}/tape.pam'); w, h = tape.size; unit = w / 220 * OVER
    scale, shift = map(float, re.search(r'scale\(([\d.]+)\) translate\((-?[\d.]+)', word['transform']).groups())
    ink = Image.new('L', (w * OVER, h * OVER)); pen = ImageDraw.Draw(ink)
    for shape in word['path'].strip('Z').split('Z'):
        points = [tuple(map(float, p.split())) for p in re.split('[ML]', shape) if p.strip()]
        pen.polygon([((110 + (x + shift) * scale) * unit, (26 + (y - 3) * scale) * unit) for x, y in points], fill=255)
    ink = ink.resize((w, h), Image.LANCZOS).rotate(.6, Image.BICUBIC).point(lambda v: int(v * .93))
    done = Image.composite(Image.new('RGBA', tape.size, (20, 16, 12, 255)), tape, ink); done.putalpha(tape.getchannel('A'))
    done.save(f'{out}/tape-{name}.webp', quality=84, method=6)
