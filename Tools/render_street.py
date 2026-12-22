"""blender -b Art/East14.blend -t 2 -P Tools/render_street.py"""
import bpy as b, math, os
from mathutils import Vector
s=b.context.scene
s.world=b.data.worlds.new('Dusk')
s.world.color=(.38,.46,.68)
b.ops.object.light_add(type='SUN',rotation=(.58,-.52,-.1))
sun=b.context.object.data
sun.energy=3
sun.color=(1,.64,.4)
sun.angle=.12
b.ops.object.camera_add()
cam=b.context.object
s.camera=cam
cam.data.type='ORTHO'
cam.data.ortho_scale=50
cam.rotation_euler.x=math.asin(.6)
cam.location=(20,-36.75,40)
s.render.engine='CYCLES'
s.cycles.samples=8
s.cycles.max_bounces=1
s.cycles.use_denoising=False
s.render.resolution_percentage=100
s.render.resolution_x=2000
s.render.resolution_y=1072
s.render.filepath=os.path.abspath('Content/Street/East14.png')
s.render.image_settings.color_mode='RGB'
b.ops.render.render(write_still=True)

# Art review camera looking along the avenue.
cam.location=(3,-16,8)
cam.rotation_euler=(Vector((18,2,3.4))-cam.location).to_track_quat('-Z','Y').to_euler()
cam.data.type='PERSP'
cam.data.lens=33
s.render.resolution_x=1200
s.render.resolution_y=630
s.cycles.samples=4
s.render.filepath=os.path.abspath('Art/StreetView.png')
b.ops.render.render(write_still=True)
