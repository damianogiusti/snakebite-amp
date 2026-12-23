"""Lettering masks for the tall sheets: python3 art/masks.py out_folder"""
import sys
from PIL import Image, ImageDraw, ImageFont

SCALE, FONT = 4, 'art/fonts/MrDafoe-Regular.ttf'


def sheet(height):
    return Image.new('L', (480 * SCALE, height * SCALE))


def write(image, text, x, y, size, stroke=0):
    draw, font = ImageDraw.Draw(image), ImageFont.truetype(FONT, size * SCALE)
    box = draw.textbbox((0, 0), text, font=font, stroke_width=stroke)
    draw.text((x * SCALE - (box[0] + box[2]) / 2, y * SCALE - (box[1] + box[3]) / 2), text, font=font, fill=255, stroke_width=stroke)
    return (box[2] - box[0]) / SCALE, (box[3] - box[1]) / SCALE


def largest(text, width, height, stroke):
    size = 200
    while True:
        w, h = write(sheet(10), text, 0, 0, size, stroke)
        if w <= width and h <= height:
            return size
        size -= 2


out = sys.argv[1]
amp = sheet(1180)
write(amp, 'Snakebite', 240, 160, largest('Snakebite', 372, 88, 2), 2)
amp.save(f'{out}/tall-logo.pgm')
for name, height in (('board', 904), ('pedals', 1592)):
    image = sheet(height)
    write(image, 'Snakebite', 176, 101, 58)
    image.save(f'{out}/tall-{name}-logo.pgm')
    sheet(height).save(f'{out}/tall-{name}-blank.pgm')
sheet(1180).save(f'{out}/tall-blank.pgm')
names = sheet(1592)
for i, name in enumerate(('Swell', 'Wah', 'Boost', 'Chorus', 'Delay')):
    write(names, name, 240 if i == 4 else 144 + 192 * (i % 2), 156 + 464 * (i // 2) + 296, 46)
names.save(f'{out}/tall-pedal-names.pgm')
