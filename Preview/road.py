# Geometry and albedo validation only. Run from NVDrive with Blender.
from pathlib import Path
src=Path('Preview/blender.py').read_text().split('for name,loc,at')[0]
src=src.replace('sc.cycles.samples=40','sc.cycles.samples=10').replace('if i in (0,61,63,116,117,118,119)','if i in (0,61,63,116,117,118,119,201,202,203,204,205)').replace('   if mask:','   if 201<=i<=205:link(img.outputs[1],bs.inputs["Roughness"])\n   if mask:')
exec(src)
cam.data.angle=math.radians(72)
cam.location=(-107.38,-13.47,3.148)
cam.rotation_euler=Vector((1,.064,-.174)).to_track_quat('-Z','Y').to_euler()
sc.render.filepath=os.path.abspath('Preview/Road03.png')
bpy.ops.render.render(write_still=True)
