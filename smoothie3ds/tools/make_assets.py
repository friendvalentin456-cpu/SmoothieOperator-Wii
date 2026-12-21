#!/usr/bin/env python3
"""Builds romfs/*.bin from the Flash captures. Output formats:
   sprites: u16 w, u16 h, then RGBA8 column-major (x*h+y)*4, y from the top
   backdrop.bin: 400x240 BGR8 already in 3DS framebuffer order
   font.bin: u8 h, 95 x u8 width, then per glyph w*h alpha bytes column-major"""
import json, os, sys, struct
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import numpy as np
HERE=os.path.dirname(os.path.abspath(__file__)); ROOT=os.path.dirname(HERE)
CAP=sys.argv[1] if len(sys.argv)>1 else '/home/claude/work/chars'
ROM=os.path.join(ROOT,'romfs'); SRC=os.path.join(ROOT,'assets_src')
CROP_Y=36   # stage rows 36..276 become the 240 rows of the top screen
def resize(im,size):
    im=im.convert('RGBa').resize(size,Image.LANCZOS); return im.convert('RGBA')
def save_spr(im,name):
    im.save(os.path.join(SRC,name+'.png'))
    a=np.asarray(im.convert('RGBA'),dtype=np.uint8)           # [y][x][4]
    col=np.ascontiguousarray(a.transpose(1,0,2))               # [x][y][4]
    with open(os.path.join(ROM,name+'.bin'),'wb') as f:
        f.write(struct.pack('<HH',im.width,im.height)); f.write(col.tobytes())
# ---------- backdrop
prof=json.load(open(os.path.join(HERE,'profile.json'))); top=prof['top']; nav=prof['nav']
def fix(a,lo,hi):
    a=list(a); 
    for x in range(lo,hi+1):
        t=(x-lo)/(hi-lo); a[x]=a[lo]*(1-t)+a[hi]*t
    return a
top=fix(top,325,485); nav=[v if v is not None else 540 for v in nav]; nav=fix(nav,325,485)
W2,H2=800,600
img=Image.new('RGB',(W2,H2),(242,242,242))
wall=Image.open(os.path.join(CAP,'L1.png')).convert('RGBA').crop((0,0,800,400))
img.paste(wall,(0,0),wall)
d=ImageDraw.Draw(img)
d.polygon([(x,top[x]) for x in range(W2)]+[(W2,H2),(0,H2)],fill=(114,144,232))
d.polygon([(x,nav[x]) for x in range(W2)]+[(W2,H2),(0,H2)],fill=(26,35,100))
stage=img.resize((400,300),Image.LANCZOS)
back=stage.crop((0,CROP_Y,400,CROP_Y+240)); back.save(os.path.join(SRC,'backdrop.png'))
a=np.asarray(back,dtype=np.uint8)                              # [y][x][rgb]
fb=np.zeros((400,240,3),np.uint8)
for x in range(400): fb[x]=a[::-1,x,::-1]                       # column x, bottom-to-top, BGR
open(os.path.join(ROM,'backdrop.bin'),'wb').write(fb.tobytes())
# ---------- ingredients (frame of ingredientsAll)
ING={'ham':1,'bacon':2,'sausage':3,'chicken':4,'hamburger':5,'watermelon':6,'banana':7,'pineapple':8,'strawberry':9,'apple':10}
for name,n in ING.items():
    im=Image.open(os.path.join(CAP,f'F149_{n}.png')); im=im.crop(im.getbbox())
    s=min(54/im.width,42/im.height); im=resize(im,(max(1,round(im.width*s)),max(1,round(im.height*s))))
    save_spr(im,'ing_'+name)
    sm=Image.open(os.path.join(CAP,f'F149_{n}.png')); sm=sm.crop(sm.getbbox()); k=min(34/sm.width,26/sm.height)
    save_spr(resize(sm,(max(1,round(sm.width*k)),max(1,round(sm.height*k)))),'sm_'+name)
# ---------- blender frames
BOX=(332,250,478,448)
frames=[1,2]+list(range(3,24))+[24,25,26]   # 0 no lid, 1 lid on, 2..22 blending, 23..25 done
for i,n in enumerate(frames):
    im=Image.open(os.path.join(CAP,f'F188_{n}.png')).crop(BOX); im=resize(im,(im.width//2,im.height//2))
    save_spr(im,f'blender_{i:02d}')
# ---------- lid
im=Image.open(os.path.join(CAP,'F203_1.png')); im=im.crop(im.getbbox()); im=resize(im,(48,round(im.height*48/im.width)))
save_spr(im,'lid')
# ---------- font
FP='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
font=ImageFont.truetype(FP,13); CH=17
ws=[];gl=[]
for c in range(32,127):
    w=max(3,int(round(font.getlength(chr(c)))))+1
    g=Image.new('L',(w,CH),0); ImageDraw.Draw(g).text((0,0),chr(c),font=font,fill=255)
    ws.append(w); gl.append(np.ascontiguousarray(np.asarray(g,dtype=np.uint8).T).tobytes())
with open(os.path.join(ROM,'font.bin'),'wb') as f:
    f.write(bytes([CH])+bytes(ws)); [f.write(g) for g in gl]
print('ok',len(os.listdir(ROM)),'files')
