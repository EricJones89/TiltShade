"""Run from project root with blender -b -t 2 -P Tools/street.py."""
import bpy as b, math, random, os
from mathutils import Vector
b.ops.wm.read_factory_settings(use_empty=True)
r=random.Random(1976)
sc=b.context.scene
mats={}
unit=None
group=None
def asset(name):
    global group
    group=b.data.objects.new(name,None)
    sc.collection.objects.link(group)
def material(c):
    if c not in mats:
        m=b.data.materials.new(c)
        m.use_nodes=True
        shader=m.node_tree.nodes.get('Principled BSDF')
        rgb=[(int(c[i:i+2],16)/255)**2.2 for i in (0,2,4)]+[1]
        shader.inputs['Base Color'].default_value=rgb
        m.diffuse_color=rgb
        if c.endswith('*'):
            shader.inputs['Emission Color'].default_value=rgb
            shader.inputs['Emission Strength'].default_value=3
        mats[c]=m
    return mats[c]
def finish(o,c):
    o.parent=group
    o.data.materials.append(material(c))
    return o
def box(x,y,z,w,d,h,c,angle=0):
    global unit
    if unit is None:
        b.ops.mesh.primitive_cube_add(size=1)
        unit=b.context.object.data.copy()
        b.data.objects.remove(b.context.object,do_unlink=True)
    o=b.data.objects.new('Block',unit.copy())
    sc.collection.objects.link(o)
    o.location=(x,y,z)
    o.scale=(w,d,h)
    o.rotation_euler.y=angle
    return finish(o,c)
def drum(x,y,z,a,h,c,top=None):
    b.ops.mesh.primitive_cone_add(vertices=16,radius1=a,radius2=a if top is None else top,depth=h,location=(x,y,z))
    return finish(b.context.object,c)
def sign(x,y,z,t,size,c):
    f=b.data.curves.new(t,'FONT')
    f.body=t
    f.align_x='CENTER'
    f.align_y='CENTER'
    f.size=size
    f.extrude=.3
    f.space_character=1.14
    o=b.data.objects.new(t,f)
    sc.collection.objects.link(o)
    o.location=(x,y,z)
    o.rotation_euler.x=math.pi/2
    finish(o,c)
black='19212a'
steel='485665'
cream='efdbac'
lit='ffbe60*'
red='bd3626'
yellow='f9a318'
asset('Avenue | asphalt and crosswalks')
box(400,-200,-3,1100,1100,6,'343943')
for y in (36,-436):
    for x in range(-100,920,40):
        box(x,y,1,39.5,68,2,r.choice(['93897c','918780','847e79']))
        box(x,y-34 if y>0 else y+34,1,39.6,4,2.4,'cab698')
for x in (-62,862):
    for y in range(-375,0,28):
        box(x,y,.12,67,10,.2,'b4afa1')
    box(x+(43 if x<0 else -43),-200,.12,3,390,.2,'b4afa1')
for x in range(0,801,50):
    for y in (-197,-203):
        box(x,y,.16,26,1.6,.25,'8b6b39')
for _ in range(1700):
    box(r.uniform(-100,900),r.uniform(-400,0),.1,r.uniform(.4,3),.55,.12,r.choice(['45474c','282f38']))
for x,y in [(88,-110),(323,-330),(712,-115),(560,-242)]:
    drum(x,y,.3,10,.3,black)
    drum(x,y,.55,8,.3,steel)
    for dx in range(-5,6,2): box(x+dx,y,.8,.8,10,.3,black)
shops=['PIZZA','RECORDS','DELI','PAWN','LAUNDRY','BAR','GROCERY','CINEMA']
for i,t in enumerate(shops):
    asset(t+' | tenement')
    x=-48+128*i
    floors=[3,3,4,3,3,4,3,3][i]
    h=44+floors*34
    brick=['823f34','b16945','994a35','755343','a75f43','863e32','ac7453','703831'][i]
    trim=[red,'1b6c64','19735b','882337','315974','8c211c','265349','b7472a'][i]
    box(x,88,h/2,127,86,h,brick)
    for j in range(85):
        box(x+r.randrange(-59,60),44.6,r.uniform(46,h-3),7,1,2,r.choice([brick,'774234','a55e43']))
    for z in (43,h-4,h):
        box(x,87,z,128,94,3.5,'b3906d' if z<h else steel)
    box(x,87,h+2,118,83,1,black)
    box(x-31,80,h+6,24,18,9,steel)
    for a in (-45,-15,15,45):
        box(x+a,43,16,25,4,29,black)
        box(x+a,40,17,21,2,20,lit if a!=15 else '39505b')
        box(x+a,38,17,1,2,21,black)
        for j in range(floors):
            z=61+34*j
            box(x+a,44,z,20,4,26,'422e2a')
            box(x+a,41,z,16,2,22,r.choice([black,black,'365064',lit]))
            box(x+a,39,z,17,1.5,1.8,black)
            box(x+a,39,z-12,22,6,2,'bf9672')
    box(x,37,37,123,10,15,trim)
    sign(x,31,37,t,13, 'fff0ac*')
    for j in range(20):
        box(x-57+j*6,31,28,6,21,2,cream if j%2 else trim).rotation_euler.x=.24
    for j in range(floors):
        z=49+34*j
        box(x,30,z,60,18,2,black)
        box(x,21,z+10,60,1,1.5,black)
        for a in range(-30,31,5): box(x+a,21,z+5,1,1,10,black)
        if j:
            for y in (22,30): box(x,y,z-17,2,1.6,46,black,.74*(-1)**j)
            for a in range(-14,15,4): box(x+a*(-1)**j,26,z-17+a,5,9,1,black)
    if i in (1,4,6):
        asset('Wood rooftop tank')
        for dx in (-12,12): box(x+23+dx,61,h+13,3,3,26,black)
        drum(x+23,61,h+37,19,33,'925e37')
        for dz in (23,34,45,52): drum(x+23,61,h+dz,19.5,1.6,black)
        drum(x+23,61,h+60,22,13,steel,1)
    asset('Street fixtures')
    drum(x-51,9,10,4,16,red)
    drum(x-51,9,18,5,4,red,2)
    box(x-51,9,12,13,4,5,red)
    if i%2:
        drum(x+42,9,31,1.4,61,'334845')
        box(x+42,1,61,2,18,2,'334845')
        box(x+42,-9,60,8,12,4,lit)
        box(x+42,7,45,30,2,8,'175744')
        sign(x+42,5,45,'E 14 ST',5,cream)
def cab(x,y):
    asset('Checker cab')
    box(x,y,9,83,32,12,yellow)
    box(x-4,y,18,47,29,11,black)
    box(x-4,y,24,44,30,3,yellow)
    box(x-4,y,28,13,6,6,lit)
    sign(x-4,y-3.5,28,'TAXI',3,black)
    for s in (-1,1):
        box(x+s*41,y,6,4,33,3,'b1b4ab')
        for j in range(15):
            box(x-21+j*3,y+s*16,12+j%2*2,3,1,2,black)
        for a in (-26,26):
            b.ops.mesh.primitive_cylinder_add(vertices=16,radius=6,depth=4,location=(x+a,y+s*15,6),rotation=(math.pi/2,0,0))
            finish(b.context.object,black)
        box(x+42,y+s*11,11,2,6,4,lit)
cab(-52,-20)
cab(855,-23)
cab(190,-425)
# Merge each prop into a reusable mesh and place its pivot at its bounds center.
for parent in [o for o in list(sc.objects) if o.type=='EMPTY']:
    b.ops.object.select_all(action='DESELECT')
    children=list(parent.children)
    for o in children: o.select_set(True)
    b.context.view_layer.objects.active=children[0]
    b.ops.object.convert(target='MESH')
    b.ops.object.join()
    obj=b.context.object
    obj.name=parent.name+' mesh'
    obj.parent=None
    b.data.objects.remove(parent,do_unlink=True)
    b.ops.object.transform_apply(location=True,rotation=True,scale=True)
    b.ops.object.origin_set(type='ORIGIN_GEOMETRY',center='BOUNDS')
    obj.location*=.05
    obj.scale=(.05,)*3
    b.ops.object.transform_apply(location=False,rotation=False,scale=True)
    mod=obj.modifiers.new('Edge highlights','BEVEL')
    mod.width=.014
    mod.segments=1
b.ops.wm.save_as_mainfile(filepath=os.path.abspath('Art/East14.blend'))
b.ops.export_scene.gltf(filepath=os.path.abspath('Art/East14.glb'),export_apply=True,export_yup=True)
