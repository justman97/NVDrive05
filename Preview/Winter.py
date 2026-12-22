"""Offline inspection renderer. Load the raw map and frames produced by Drive.cpp.
This is a lighting approximation, not the UE RHI. RGB frames on stdout.
Example: python Preview/Winter.py frames.bin | ffmpeg -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -pix_fmt yuv420p drive.mp4"""
from pathlib import Path
import numpy as np,moderngl as gl,math,sys,struct,os,time
from PIL import Image
ctx=gl.create_standalone_context(backend="egl")
W,H=map(int,os.getenv('SIZE','1280x720').split('x'))
dusk=int(os.getenv("DUSK","1"))
def framebuffer(w,h):
    return ctx.framebuffer(ctx.texture((w,h),4),ctx.depth_renderbuffer((w,h)))
main=framebuffer(W,H)
mirror=framebuffer(400,160)
sine,cosine=math.sin,math.cos
def rot(x,y,z):
    a,b,c=sine(x),sine(y),sine(z)
    d,e,f=cosine(x),cosine(y),cosine(z)
    return np.array([[f,-c,0],[c,f,0],[0,0,1]])@np.array([[e,0,-b],[0,1,0],[b,0,e]])@np.array([[1,0,0],[0,d,a],[0,-a,d]])
common="""#version 330
uniform vec3 eye;
uniform mat3 camera;
uniform vec2 lens;
vec4 project(vec3 position){
    vec3 cam=camera*(position-eye);
    return vec4(cam.xy*lens,cam.z*1.00012-.060,cam.z);
}
"""
air="""
uniform sampler2D clouds;
uniform int evening;
vec3 skyRGB(vec3 d){
    float u=.5+atan(d.y,d.x)/6.2831853;
    float v=clamp(1.-(asin(clamp(d.z,-1.,1.))+.049)/1.62,.002,.998);
    vec3 srgb=textureLod(clouds,vec2(u,v),0.).rgb;
    return pow(srgb,vec3(2.2))*(evening==1?.64:1.55);
}
"""
mesh=ctx.program(vertex_shader=common+"""
in vec3 co,normal,color;
in vec2 uv;
out vec3 p,n,albedo;
out vec2 st;
uniform mat3 transform;
uniform vec3 centre;
void main(){
    p=transform*co+centre;
    n=transform*normal;albedo=color;st=uv;
    gl_Position=project(p);
}""",fragment_shader="""#version 330
in vec3 p,n,albedo;
in vec2 st;
out vec4 frag;
uniform vec3 eye;
uniform sampler2D diffuse;
uniform sampler2D bumps;
uniform sampler2D adjacent,nexth;
"""+air+"""
uniform vec4 props;
uniform vec3 car;
uniform vec2 heading;
uniform int id,style;
uniform vec2 lamps[5];
uniform vec2 dials;
vec3 fogColor(){return evening==1?vec3(.117,.178,.264):vec3(.48,.58,.7);}
float dial(vec2 d,float level){
    float angle=mod(atan(d.y,d.x)-2.27+6.2832,6.2832);
    float rad=length(d);
    float tick=step(96.,rad)*step(rad,116.)*step(angle,4.90)*step(.68,cos(angle*61.74));
    float needle=step(abs(angle-level*4.885),.038)*step(44.,rad)*step(rad,102.);
    return max(needle,tick);
}
int digits[10]=int[10](119,36,93,109,46,107,123,37,127,111);
float number(vec2 d,int num){
    vec2 k=abs(d);
    if(k.x>19.||k.y>33.)return 0.;
    int q=k.x>13.?((d.x>0.?2:1)+(d.y>0.?3:0)):(k.y>26.?(d.y>0.?6:0):k.y<3.?3:-1);
    return q>=0&&(digits[num]&(1<<q))!=0?1.:0.;
}
void main(){
    vec4 texel=texture(diffuse,st);if(st==vec2(0))texel=vec4(1);
    if(style==1&&texel.a<.33)discard;
    if(id==214){frag=vec4(vec3(.015,.028,.04),.81*texel.a);return;}
    if(id==215){frag=vec4(albedo,evening==1?.64*texel.a*(1.-smoothstep(100.,165.,distance(p,eye))):0.);return;}
    if(id==90){frag=texture(diffuse,vec2(st.x,1.-st.y));return;}
    if(id==74){
        vec2 d=st*vec2(768,296)-vec2(384.,148.);
        float arc=dial(d+vec2(240,0),dials.y/6500.)+dial(d-vec2(240,0),dials.x/180.);
        float text=number(d+vec2(23.,-21.),int(dials.x+.5)/10)+number(d-vec2(23.,21.),int(dials.x+.5)%10);
        frag=vec4(vec3(.035,.076,.13)+text*vec3(.88,.96,1.)+arc*vec3(.22,.74,.98),1.);
        return;
    }
    vec3 normal=normalize(n);
    bool road=id>=201&&id<=205;
    if(road||id==103){
        vec3 surface=texture(bumps,st).rgb*2.-1.;
        if(road){
            texel=mix(texel,texture(adjacent,st),albedo.b);
            surface=normalize(mix(surface,2.*texture(nexth,st).rgb-1.,albedo.b));
        }
        vec2 a=dFdx(st),b=dFdy(st);
        float det=a.x*b.y-b.x*a.y;
        if(abs(det)>1.e-11){
            vec3 t=normalize((dFdx(p)*b.y-dFdy(p)*a.y)*sign(det));
            vec3 bitan=normalize((dFdy(p)*a.x-dFdx(p)*b.x)*sign(det));
            normal=normalize(normal*surface.z+t*surface.x+bitan*surface.y);
        }
    }
    vec3 ray=eye-p;
    float dist=length(ray);
    ray/=dist;
    vec3 rgb=(road?albedo.rrr:albedo)*pow(abs(texel.rgb),vec3(2.2));
    vec3 fog=fogColor();
    vec3 lightdir=normalize(vec3(-.53,-.85,evening==1?.114:.305));
    float sunlight=max(dot(normal,lightdir),0.);
    vec3 diffuseLight=evening==1?vec3(.176,.26,.432)*(.74+.26*normal.z)+vec3(.27,.26,.31)*sunlight:
        vec3(.6,.71,.86)*(.69+.31*normal.z)+vec3(1.26,1.08,.90)*sunlight;
    float gloss=road||id==83||id==103?1.-texel.a:1.-props.x;
    vec3 world=p-car;
    vec3 rel=vec3(dot(world.xy,heading),dot(world.xy,vec2(-heading.y,heading.x)),world.z);
    float pool=0.;
    for(int i=0;i<5;i++){
        vec3 delta=vec3(lamps[i],10.85)-p;
        float len=length(delta);
        pool+=smoothstep(.48,.91,delta.z/len)*(1.-smoothstep(10.,22.,len))*max(0.,dot(normal,delta/len))*490./max(len*len,4.);
    }
    if(evening==1)diffuseLight+=pool*vec3(.38,.197,.082);
    if(rel.x>2.24&&evening==1){
        float beam=0.;
        for(int i=-1;i<=1;i+=2){
            vec3 off=rel-vec3(2.24,float(i)*.64,.88);
            float len=length(off);
            float ramp=smoothstep(.951,.995,dot(off/len,normalize(vec3(1.,.059*float(i),-.064))));
            beam+=1450.*ramp*(1.-smoothstep(17.,42.,len))*max(-off.z/len,.002)/max(1.,len*len);
        }
        diffuseLight+=beam*vec3(.24,.275,.32);
    }
    vec3 refl=reflect(-ray,normal);
    vec3 sky=mix(vec3(.032,.042,.063),skyRGB(refl),smoothstep(-.06,.32,refl.z));
    float rim=pow(clamp(1.-abs(dot(normal,ray)),0.,1.),4.);
    float emission=id==8?(evening==1?5.8:1.3):(id==88?.75:(id==207||id==97||id==98?1.05:props.z));
    if((id>=106&&id<=108)||id==127)emission=evening==1?2.45*texel.a:0.;
    if(id==46)emission=evening==1?1.32:.05;
    if(id==91||id==95||id==99)emission=.145;
    vec3 linear=rgb*(diffuseLight+emission)+sky*gloss*gloss*(.063+rim*.58+.33*props.y);
    linear=mix(linear,fog,min(.66,1.-exp(-(evening==1?.0056:.004)*max(0.,dist-(evening==1?40.:73.)))));
    linear=linear*(1.+linear*.18)/(linear+.84);
    float alpha=id==84?.235*texel.a+.23*rim:props.w*texel.a;
    frag=vec4(pow(max(linear,vec3(0)),vec3(.4545)),style==2?alpha:1.);
}""")
snow=ctx.program(vertex_shader=common+"""
in vec3 co;
in vec4 color;
in vec2 uv;
out vec4 tint;
out vec2 st;
void main(){gl_Position=project(co);tint=color;st=uv;}
""",fragment_shader="""#version 330
in vec4 tint;
in vec2 st;
uniform sampler2D diffuse;
out vec4 frag;
void main(){
    vec3 light=tint.rgb*1.45;
    vec3 rgb=pow(light*(1.+light*.18)/(light+.84),vec3(.4545));
    frag=vec4(rgb,tint.a*texture(diffuse,st).a);
}""")
sky=ctx.program(vertex_shader="""#version 330
out vec2 v;
void main(){v=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);gl_Position=vec4(v,1.,1.);}""",fragment_shader="""#version 330
in vec2 v;
uniform mat3 camera;
uniform vec2 lens;
"""+air+"""
out vec4 frag;
void main(){
    vec3 d=normalize(transpose(camera)*vec3(v/lens,1.));
    vec3 c=skyRGB(d);
    frag=vec4(pow(c*(1.+c*.18)/(c+.84),vec3(.4545)),1.);
}""")
tri=ctx.vertex_array(sky,[])
def uniform(p,k,m):
    p[k].write(np.ascontiguousarray(m.T,dtype='f').tobytes())
textures={}
def load(tex):
    if tex not in textures:
        name=tex if str(tex).endswith('_N') else 'T%s'%tex
        img=Image.open('Import/%s.png'%name).convert('RGBA')
        t=textures[tex]=ctx.texture(img.size,4,img.tobytes())
        t.build_mipmaps()
        t.anisotropy=4. if tex!=999 else 1.
    return textures[tex]
atlas=load('_Spindrift')
for shader in (sky,mesh):
    shader['clouds'].value=1
    shader['evening'].value=dusk
mesh['bumps'].value=2
mesh['adjacent'].value=3
mesh['nexth'].value=4
maps={i+201:load(f'Lane{i}_N') for i in range(5)}
maps[103]=load('Rubber_N')
background=load(220+dusk)
pool=ctx.buffer(reserve=2048*6*36,dynamic=True)
cloud=ctx.vertex_array(snow,[(pool,'3f 2f 4f','co','uv','color')])
parts=[]
lampPoints={}
with open('Content/DriveData/Lenina.bin','rb') as binary:
    magic,edges,sections=struct.unpack('<4sii',binary.read(12))
    piv=np.frombuffer(binary.read(72),'<f4').reshape(6,3)*.01
    piv[:,0]-=.186;piv[5,2]-=.037
    binary.seek(edges*24,1)
    for _ in range(sections):
        part,tile,i,tex,mask,n,ni,*params=struct.unpack('<7i4f',binary.read(44))
        data=np.frombuffer(binary.read(n*44),'<f4').reshape(n,11).copy()
        idx=binary.read(ni*4)
        if i==220:continue
        data[:,:3]*=.01
        if part<0 and (data[:,0].max()<-660 or data[:,0].min()>-160 or data[:,1].min()>220 or data[:,1].max()<-150):continue
        if i==8:
            for x,y,z in data[:,:3]:
                if abs(z-10.887)<.001 and abs(y+.06*x)<10.5:
                    lampPoints.setdefault(round(float(x)),[]).append(float(y))
        vao=ctx.vertex_array(mesh,[(ctx.buffer(data.tobytes()),'3f 3f 2f 3f','co','normal','uv','color')],ctx.buffer(idx))
        parts.append((mask,part,i,mirror.color_attachments[0] if i==90 else load(tex if tex>=0 else 999),params,vao))
parts.sort(key=lambda t:(t[0],t[1],t[2]))
lamps=[(float(x),.5*(min(ys)+max(ys))) for x,ys in lampPoints.items() if max(ys)-min(ys)>4]
def frame(values,particles):
    _,seat,x,y,yaw,pitch,roll,heave,wheel=values[:9]
    direction=rot(0,0,yaw)
    sprung=rot(roll,pitch,yaw)
    origin=np.array([x,y,.068])
    body=origin+np.array([0,0,heave])
    axis=np.array([-.90432581,0,.42684287])
    skew=np.cross(axis,np.eye(3)).T
    steering=np.eye(3)+sine(wheel)*skew+(1.-cosine(wheel))*(skew@skew)
    transforms={-1:(np.eye(3),np.zeros(3)),0:(sprung,body+sprung@piv[0]),
                5:(sprung@steering,body+sprung@piv[5])}
    for j in range(4):
        transforms[j+1]=(rot(0,-values[9+j],yaw+(values[j+13] if j<2 else 0.)),origin+direction@piv[1+j]+[0,0,values[j+34]])
    mesh['lamps'].write(np.array(sorted(lamps,key=lambda a:abs(a[0]-x))[:5],dtype='f').tobytes())
    mesh['car'].value=tuple(origin);mesh['heading'].value=(cosine(yaw),sine(yaw))
    mesh['dials'].value=tuple(values[28:30])
    pool.write(particles)
    for rear in ([True,False] if seat else [False]):
        if rear:
            eye=origin+direction@np.array([-1.92,0,1.56])
            basis=rot(0,-.06981,yaw+math.pi).T[[1,2,0]]
            scale=1/math.tan(105*math.pi/360)
            target=mirror
        else:
            eye=values[15:18]
            basis=values[18:27].reshape(3,3)[[1,2,0]]
            scale=1/math.tan(values[27]*math.pi/360)
            target=main
        target.use()
        target.clear()
        for shader in (mesh,sky,snow):
            if shader!=sky:shader['eye'].value=tuple(eye)
            uniform(shader,'camera',basis)
            shader['lens'].value=(scale,scale*target.size[0]/target.size[1])
        ctx.disable(gl.DEPTH_TEST|gl.BLEND)
        background.use(1)
        maps[201].use(2)
        load(203).use(3)
        maps[203].use(4)
        tri.render(vertices=3)
        ctx.enable(gl.DEPTH_TEST)
        target.depth_mask=True
        last=-99;trans=False
        for style,part,i,texture,params,vao in parts:
            if rear and part>=0:continue
            if style==2 and not trans:
                target.depth_mask=False;ctx.enable(gl.BLEND);trans=True
            key=6 if i==214 else part
            if last!=key:
                matrix,position=transforms[part] if key!=6 else (direction,origin+direction@piv[0])
                uniform(mesh,'transform',matrix)
                mesh['centre'].value=tuple(position)
                last=key
            mesh['props'].value=tuple(params)
            mesh['id'].value=i;mesh['style'].value=style
            texture.use()
            if i in maps:maps[i].use(2)
            if 201<=i<=205:
                nxt=202 if i==201 else 203
                load(nxt).use(3);maps[nxt].use(4)
            if i==215:ctx.blend_func=gl.SRC_ALPHA,gl.ONE
            vao.render()
            if i==215:ctx.blend_func=gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA
        ctx.enable(gl.BLEND)
        target.depth_mask=False
        atlas.use()
        cloud.render(vertices=len(particles)//36)
        target.depth_mask=True
    return np.frombuffer(main.read(components=3,alignment=1),'u1').reshape(H,W,3)[::-1].tobytes()
start=time.time()
with open(sys.argv[1],'rb') as f:
    select=set(map(int,sys.argv[2:]))
    for index in range(240):
        info=np.frombuffer(f.read(38*8),'<f8')
        verts=f.read(int(info[0])*4)
        if select and index not in select:continue
        sys.stdout.buffer.write(frame(info,verts))
        if index%24==0 or select:print(index,time.time()-start,file=sys.stderr)
