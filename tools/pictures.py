#!/usr/bin/env python3
"""Draws the pictures that every SpIDE program can use and writes lib/pictures.c. Needs Pillow.   tools/pictures.py > lib/pictures.c
Copyright (c) 2026 Francis C Bullen. MIT licence."""
from PIL import Image, ImageDraw
import struct
V=[0,15,1,2,4,6,3,5,7,8,9,10,12,14,11,13]          # the value of each of the VDI's colours in GEM's standard format
def new(): im=Image.new('P',(32,32),0); return im,ImageDraw.Draw(im)
def pack(im,planes):
    b=b''
    for y in range(32):
        for k in range(planes):
            r=[0]*4
            for x in range(32):
                p=im.getpixel((x,y)); v=V[p] if planes==4 else p
                if v>>k&1: r[x>>3]|=128>>(x&7)
            i=0
            while i<4:
                j=i
                if r[i] in (0,255):
                    while j<4 and r[j]==r[i]: j+=1
                    b+=bytes([(128 if r[i] else 0)|(j-i)])
                else:
                    while j<4 and r[j] not in (0,255): j+=1
                    b+=bytes([128,j-i]+r[i:j])
                i=j
    return struct.pack('>8H',1,8,planes,2,372,372,32,32)+b           # without a palette: the VDI's usual colours
def mono(im,dark={1,4,10,12,15}):
    o,d=new()
    for y in range(32):
        for x in range(32): p=im.getpixel((x,y)); o.putpixel((x,y),1 if p in dark or (p==9 and (x+y)&1) else 0)
    return o
pics={}
im,d=new()                                      # disk: a drive
d.rectangle((1,9,30,24),fill=8,outline=1); d.line((2,10,29,10),fill=0); d.line((2,10,2,23),fill=0); d.line((2,23,29,23),fill=9); d.line((29,10,29,23),fill=9); d.rectangle((5,15,22,17),fill=1); d.rectangle((25,18,27,20),fill=3,outline=1); pics['disk']=im
im,d=new()                                      # folder
d.polygon([(2,7),(12,7),(15,10),(29,10),(29,26),(2,26)],fill=6,outline=1); d.line((3,12,28,12),fill=0); d.line((3,25,28,25),fill=14); d.line((28,12,28,25),fill=14); pics['folder']=im
im,d=new()                                      # program: a window
d.rectangle((2,4,29,27),fill=8,outline=1); d.rectangle((3,5,28,10),fill=4); d.line((2,11,29,11),fill=1); d.rectangle((5,14,17,16),fill=9); d.rectangle((5,19,22,21),fill=9); d.rectangle((25,6,27,9),fill=0); pics['program']=im
im,d=new()                                      # file
d.polygon([(6,2),(20,2),(26,8),(26,29),(6,29)],fill=8,outline=1); d.polygon([(20,2),(20,8),(26,8)],fill=9,outline=1)
for y in (12,16,20,24): d.line((9,y,23,y),fill=9)
pics['file']=im
def trash(full):
    im,d=new(); d.polygon([(6,10),(25,10),(23,30),(8,30)],fill=8,outline=1)
    for x in (11,15,19): d.line((x,13,x+(x==11)-(x==19),27),fill=9); d.line((x+1,13,x+1+(x==11)-(x==19),27),fill=0)
    if full: d.polygon([(8,9),(10,4),(14,6),(17,2),(21,5),(23,9)],fill=0,outline=1); d.line((12,8,18,5),fill=9)
    else: d.rectangle((4,6,27,9),fill=8,outline=1); d.rectangle((13,3,18,6),outline=1)
    return im
pics['trash']=trash(0); pics['trash_full']=trash(1)
o='/* Pictures that every program can use: "*disk", "*folder"... in the designer, &pic_disk in code. As .IMG files, each after its\n * length; in colour, and for two colours. Made by tools/pictures.py. Copyright (c) 2026 Francis C Bullen. MIT licence. */\n#include <stdint.h>\n#include <icon.h>\n'
for n,im in pics.items():
    for s,b in (('c',pack(im,4)),('m',pack(mono(im),1))):
        w=struct.pack('>L',len(b))+b+b'\0'*((-len(b))%4); v=struct.unpack('>%dL'%(len(w)//4),w)
        o+='static const uint32_t %s_%s[] = { %s };\n'%(n,s,','.join('%#x'%x if x>9 else str(x) for x in v))
    o+='PICTURE pic_%s = { %s_c, %s_m, 0 };\n'%(n,n,n)
print(o,end='')
