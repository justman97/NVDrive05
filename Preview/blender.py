import bpy,math,mathutils,struct,numpy as np,os
from mathutils import Vector
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
f=open("Content/DriveData/Lenina.bin","rb")
def read(fmt):return struct.unpack('<'+fmt,f.read(struct.calcsize('<'+fmt)))
magic,ec,sections=read("4sii")
piv=np.array(read('18f')).reshape(6,3)
read(str(ec*6)+'f')
mats={}
yaw=-.064
base=np.array([-100,13,.068])
for z in range(sections):
 p,t,i,tex,mask,n,ni,r,metal,glow,alpha=read("7i4f")
 a=np.frombuffer(f.read(n*44),'<f4').reshape(n,11)
 idx=np.frombuffer(f.read(ni*4),'<i4')
 if p<0 and (a[:,0].max()<-34000 or a[:,0].min()>41000):continue
 pos=a[:,:3].copy()
 if p>=0:
  pos+=piv[p]
  pos=pos@np.array([[math.cos(yaw),math.sin(yaw),0],[-math.sin(yaw),math.cos(yaw),0],[0,0,1]])+base*100
 pos[:,1]*=-1
 mesh=bpy.data.meshes.new(str(i))
 mesh.vertices.add(n);mesh.vertices.foreach_set('co',(pos*.01).astype('f').ravel())
 mesh.loops.add(ni);mesh.loops.foreach_set('vertex_index',idx)
 mesh.polygons.add(ni//3);mesh.polygons.foreach_set('loop_start',np.arange(0,ni,3,dtype='i'));mesh.update()
 col=mesh.color_attributes.new('tint','FLOAT_COLOR','POINT')
 col.data.foreach_set('color',np.column_stack([a[:,8:],np.ones(n)]).astype('f').ravel())
 uv=mesh.uv_layers.new();u=a[idx,6:8].copy();u[:,1]=1-u[:,1];uv.data.foreach_set('uv',u.ravel())
 obj=bpy.data.objects.new(str(i),mesh);sc.collection.objects.link(obj)
 if i not in mats:
  m=mats[i]=bpy.data.materials.new(str(i));m.use_nodes=True
  nd=m.node_tree.nodes;link=m.node_tree.links.new
  bs=nd.get("Principled BSDF")
  bs.inputs['Roughness'].default_value=r;bs.inputs['Metallic'].default_value=metal
  bs.inputs['Alpha'].default_value=alpha
  v=nd.new('ShaderNodeVertexColor');v.layer_name='tint';color=v.outputs[0]
  if tex>=0:
   img=nd.new('ShaderNodeTexImage');img.image=bpy.data.images.load(os.path.abspath('Import/T%d.png'%tex),check_existing=True)
   mix=nd.new('ShaderNodeMixRGB');mix.blend_type='MULTIPLY';mix.inputs[0].default_value=1
   link(color,mix.inputs[1]);link(img.outputs[0],mix.inputs[2]);color=mix.outputs[0]
   if mask:link(img.outputs[1],bs.inputs['Alpha'])
  link(color,bs.inputs[0]);link(color,bs.inputs['Emission Color']);bs.inputs['Emission Strength'].default_value=glow
 mesh.materials.append(mats[i])
 if i in (0,61,63,116,117,118,119):obj.visible_shadow=False
sc.world=bpy.data.worlds.new("Sky");sc.world.use_nodes=True
nt=sc.world.node_tree;sky=nt.nodes.new('ShaderNodeTexSky');sky.sky_type='NISHITA';sky.sun_elevation=.24;sky.sun_rotation=2.3;sky.sun_disc=False;sky.air_density=1.2
nt.links.new(sky.outputs[0],nt.nodes['Background'].inputs[0]);nt.nodes['Background'].inputs[1].default_value=.31
bpy.ops.object.light_add(type='SUN');sun=bpy.context.object;sun.rotation_euler=Vector((.47,-.74,-.45)).to_track_quat('-Z','Y').to_euler();sun.data.energy=3.1;sun.data.color=(1,.81,.62);sun.data.angle=.07
bpy.ops.object.camera_add();cam=sc.camera=bpy.context.object;cam.data.lens=25
sc.render.engine='CYCLES';sc.cycles.samples=40;sc.cycles.max_bounces=3;sc.cycles.use_denoising=False
sc.render.resolution_x=1120;sc.render.resolution_y=630;sc.render.resolution_percentage=100
for name,loc,at in [('Lenina',(-108,-12.49,3.35),(-90,-13.7,.28)),('GreenPark',(81,-152,10),(10,-108,12))]:
 cam.location=loc;cam.rotation_euler=(Vector(at)-Vector(loc)).to_track_quat('-Z','Y').to_euler()
 sc.render.filepath=os.path.abspath('Preview/'+name+'.png');bpy.ops.render.render(write_still=True)
