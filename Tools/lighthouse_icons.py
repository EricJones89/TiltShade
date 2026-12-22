"""Bake placement GIFs and an Unreal atlas from the same 20 fps frames (Pillow)."""
from PIL import Image, ImageDraw
from math import sin, cos, radians
from pathlib import Path

# Name, duration in frames, beam angle, coverage radius, angular speed.
icons = [
    ('Sentinel',40,45,39,0),
    ('Watchman',160,35,43,45),
    ('Beacon',40,360,26,0),
    ('Floodlight',40,120,32,0),
    ('Twins',80,30,39,45),
    ('Strobe',100,360,35,0),
    ('Needle',40,14,44,0),
]
out=Path('Art/Lighthouses')
out.mkdir(parents=True,exist_ok=True)
atlas=Image.new('RGBA',(1536,3072))
index=0
def frame(name,n,width,radius,speed):
    im=Image.new('RGBA',(384,384))
    d=ImageDraw.Draw(im)
    def disk(r,c,stroke=0):
        bounds=(192-r*4,)*2+(192+r*4,)*2
        if stroke: d.ellipse(bounds,outline=c,width=stroke*4)
        else: d.ellipse(bounds,fill=c)
    disk(46,'#0d1721')
    disk(45,'#547080',1)
    for a in range(0,360,30):
        d.line([(192+4*r*cos(radians(a)),192+4*r*sin(radians(a))) for r in (40,44)],'#74919b',5)
    on=name!='Strobe' or n<40
    if on:
        for shift in ([0,180] if name=='Twins' else [0]):
            start=speed*n/20+shift-width/2
            def arc(r,color):
                d.arc((192-r*4,)*2+(192+r*4,)*2,start,start+width,color,8)
            colors=('#947b43','#c6b375','#fff2af') if name=='Needle' else ('#975125','#d98427','#ffbd49')
            for r,c in zip((radius,.78*radius,.48*radius),colors):
                d.pieslice((192-r*4,)*2+(192+r*4,)*2,start,start+width,c)
            arc(radius,'#ffe598')
            if not speed: arc(9+(radius-9)*(n%40)/40,'#fff7bd')
    else:
        disk(radius,'#6a5949',1)
        d.arc((52,52,332,332),-90,-90+360*(n-40)/60,'#a5b7be',9)
    disk(10,'#101925')
    disk(7,'#fff2c0' if on else '#748593')
    disk(4,'#b8f4e1' if name=='Needle' else '#ffac29' if on else '#273440')
    return im.resize((96,96),Image.Resampling.LANCZOS)

offsets=[]
for name,count,width,radius,speed in icons:
    offsets.append((index,count,name))
    frames=[]
    for n in range(count):
        im=frame(name,n,width,radius,speed)
        atlas.paste(im,(index%16*96,index//16*96))
        index+=1
        gif=Image.new('RGB',im.size,'#0d1721')
        gif.paste(im,mask=im.getchannel('A'))
        frames.append(gif)
    frames[0].save(out/(name+'.gif'),save_all=True,append_images=frames[1:],duration=50,loop=0)
assert index<=16*32, "Lighthouse atlas capacity exceeded"
atlas.save('Content/Street/LighthouseIcons.png')
Path('Source/TiltShade/IconFrames.inl').write_text(''.join(
    '    {%d,%d}, // %s\n'%row for row in offsets))

