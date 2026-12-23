#!/bin/sh
# Rebuilds plugin/images and web/images from the 3D scenes. Quality: ./art/make.sh [samples]
cd "$(dirname "$0")/.." && mkdir -p build/art && O=build/art
clang++ -arch arm64 -std=c++17 -O3 -ffast-math -o $O/render art/render.cpp || exit 1
arch -arm64 /usr/bin/python3 - <<'P'
from PIL import Image, ImageDraw, ImageFont
W,H,S=1120,724,4
im=Image.new('L',(W*S,H*S)); d=ImageDraw.Draw(im); cx,cy=W*S//2,210*S; stroke=round(.7*S)
# largest size that fits the grille, centred on the ink rather than on the font's box
for size in range(300,60,-2):
    f=ImageFont.truetype('art/fonts/MrDafoe-Regular.ttf',size*S); b=d.textbbox((0,0),'Snakebite',font=f,stroke_width=stroke)
    if b[2]-b[0]<=640*S and b[3]-b[1]<=158*S: break
d.text((cx-(b[0]+b[2])/2,cy-(b[1]+b[3])/2),'Snakebite',font=f,fill=255,stroke_width=stroke); print('logo',size,(b[2]-b[0])//S,(b[3]-b[1])//S)
im.save('build/art/logo.pgm')
P
arch -arm64 /usr/bin/python3 - <<'P'
from PIL import Image, ImageDraw, ImageFont
W,H,S=1120,724,4
im=Image.new('L',(W*S,H*S)); d=ImageDraw.Draw(im); f=ImageFont.truetype('art/fonts/MrDafoe-Regular.ttf',58*S); b=d.textbbox((0,0),'Snakebite',font=f)
d.text((W*S//2-(b[0]+b[2])/2,133*S-(b[1]+b[3])/2),'Snakebite',font=f,fill=255); im.save('build/art/board-logo.pgm'); Image.new('L',(W*S,H*S)).save('build/art/blank.pgm')
im=Image.new('L',(W*S,H*S)); d=ImageDraw.Draw(im); f=ImageFont.truetype('art/fonts/MrDafoe-Regular.ttf',46*S)
for i,t in enumerate(('Swell','Wah','Boost','Chorus','Delay')): b=d.textbbox((0,0),t,font=f); d.text(((176+192*i)*S-(b[0]+b[2])/2,492*S-(b[1]+b[3])/2),t,font=f,fill=255)
im.save('build/art/pedal-names.pgm')
P
N=${1:-12}
$O/render head $O/logo.pgm $O/amp.pam $((N * 2)) $O/blank.pgm 1
$O/render head $O/board-logo.pgm $O/pedals.pam $((N * 2)) $O/pedal-names.pgm 3
$O/render head $O/board-logo.pgm $O/board.pam $((N * 2)) $O/blank.pgm
# the same three upright, for phones
arch -arm64 /usr/bin/python3 art/masks.py $O
$O/render head $O/tall-logo.pgm $O/tall-amp.pam $((N * 2)) $O/tall-blank.pgm 1 tall
$O/render head $O/tall-pedals-logo.pgm $O/tall-pedals.pam $((N * 2)) $O/tall-pedal-names.pgm 3 tall
$O/render head $O/tall-board-logo.pgm $O/tall-board.pam $((N * 2)) $O/tall-board-blank.pgm 0 tall
[ -z "$2" ] && $O/render knob - $O/knob.pam $N
$O/render lever - $O/lever $N; $O/render selector - $O/selector $((N * 3)); $O/render lamp - $O/lamp- $((N * 3))
arch -arm64 /usr/bin/python3 - <<'P'
import sys, os; sys.path.insert(0,'art')
from pam import load
from PIL import Image
o='plugin/images/'
load('build/art/amp.pam').convert('RGB').save(o+'amp.jpg',quality=93,subsampling=0)
load('build/art/pedals.pam').convert('RGB').save(o+'pedals.jpg',quality=93,subsampling=0)
load('build/art/board.pam').convert('RGB').save(o+'board.jpg',quality=93,subsampling=0)
os.makedirs('web/images',exist_ok=True)
for n in ('amp','pedals','board'): load(f'build/art/tall-{n}.pam').convert('RGB').save(f'web/images/tall-{n}.jpg',quality=88)
for n in ('knob','lever-lead','lever-clean','lamp-amber','lamp-red','lamp-board'):
    if os.path.exists(f'build/art/{n}.pam'): load(f'build/art/{n}.pam').save(o+{'lever-lead':'toggle-on','lever-clean':'toggle-off'}.get(n,n)+'.png')
# a folded sheet of paper for the menus, 460 x 640 points
from PIL import ImageDraw, ImageFilter, ImageChops
w,h=920,1280; n=Image.effect_noise((w,h),26).filter(ImageFilter.GaussianBlur(.8)); big=Image.effect_noise((w//90,h//90),90).resize((w,h),Image.BICUBIC)
g=Image.new('L',(w,h),128); d=ImageDraw.Draw(g)
for y in (h//3,2*h//3): d.rectangle([0,y-5,w,y-1],fill=112); d.rectangle([0,y,w,y+4],fill=150)
d.rectangle([w//2-5,0,w//2-1,h],fill=114); d.rectangle([w//2,0,w//2+4,h],fill=148); g=g.filter(ImageFilter.GaussianBlur(3))
def mixch(c): return ImageChops.add(ImageChops.add(Image.new('L',(w,h),c),n.point(lambda v:v//6),1,-21),ImageChops.add(big.point(lambda v:v//34),g.point(lambda v:v//2),1,-67))
Image.merge('RGB',[mixch(c) for c in (226,216,192)]).save(o+'paper.jpg',quality=88)
s=Image.new('RGBA',(168*5,168))
for i in range(5): s.paste(load(f'build/art/selector{i}.pam'),(168*i,0))
s.save(o+'selector.png')
P
rm -f plugin/images/plate.jpg; ls -l plugin/images
