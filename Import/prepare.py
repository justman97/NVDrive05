"""One-time unattended asset import, invoked by Start.bat in UE 5.6."""
from pathlib import Path
import unreal as u
import traceback

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
src=root/'Import'
dest='/Game/Drive'
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
mel=u.MaterialEditingLibrary
prop=u.MaterialProperty

def load(name):
    asset=lib.load_asset(dest+'/'+name)
    if not asset: raise RuntimeError('Missing asset '+name)
    return asset

def material(name,blend):
    path=dest+'/'+name
    m=load(name) if lib.does_asset_exist(path) else tools.create_asset(name,dest,u.Material,u.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    m.set_editor_property('two_sided',True)
    m.set_editor_property('blend_mode',blend)
    def node(cls,x,y,**attrs):
        result=mel.create_material_expression(m,cls,x,y)
        for k,v in attrs.items(): result.set_editor_property(k,v)
        return result
    def connect(a,b,pin,channel=''):
        if not mel.connect_material_expressions(a,channel,b,pin): raise RuntimeError('Input '+pin)
    def output(a,p,channel=''):
        if not mel.connect_material_property(a,channel,p):raise RuntimeError('Output '+str(p))
    def scalar(key,value,y):
        return node(u.MaterialExpressionScalarParameter,-540,y,parameter_name=key,default_value=value)
    first={'M_Spindrift':'T_Spindrift','M_Sky':'T220','M_Halo':'T215','M_Windows':'T216',
           'M_Paint':'T211','M_VehicleGlass':'T212','M_Tyres':'T213','M_Contact':'T214'}
    if name=="M_Paint" and all(hasattr(prop,key) for key in ("MP_CUSTOM_DATA_0","MP_CUSTOM_DATA_1")) and hasattr(u.MaterialShadingModel,"MSM_CLEAR_COAT"):
        m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_CLEAR_COAT)
        output(scalar('ClearCoat',.72,510),prop.MP_CUSTOM_DATA_0)
        output(scalar('CoatRoughness',.18,630),prop.MP_CUSTOM_DATA_1)
    if name.startswith('M_Road'):first[name]='T20'+str(int(name[-1])+1)
    tex=node(u.MaterialExpressionTextureSampleParameter2D,-1080,-340,parameter_name='ColorMap',texture=load(first.get(name,'T999')))
    vertex=node(u.MaterialExpressionVertexColor,-1080,-600)
    mix=node(u.MaterialExpressionMultiply,-750,-400)
    road=name.startswith('M_Road')
    border=road and name!='M_Road2'
    def blendmap(first,second,y,channel=''):
        lerp=node(u.MaterialExpressionLinearInterpolate,-850,y)
        connect(first,lerp,'A',channel);connect(second,lerp,'B',channel)
        connect(vertex,lerp,'Alpha','B')
        return lerp
    color=tex
    if border:
        target=1 if name=='M_Road0' else 2
        neighbour=node(u.MaterialExpressionTextureSample,-1340,10,texture=load('T20'+str(target+1)))
        color=blendmap(tex,neighbour,-240)
    connect(color,mix,'A')
    connect(vertex,mix,'B','R' if road else '')
    if name=='M_Spindrift':
        m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        coverage=node(u.MaterialExpressionMultiply,-610,100)
        connect(tex,coverage,'A','A')
        connect(vertex,coverage,'B','A')
        output(coverage,prop.MP_OPACITY)
        sunlit=node(u.MaterialExpressionMultiply,-290,-300)
        connect(mix,sunlit,'A')
        connect(scalar('LightScale',1.45,-90),sunlit,'B')
        output(sunlit,prop.MP_EMISSIVE_COLOR)
        mel.recompile_material(m)
        if not lib.save_loaded_asset(m,False): raise RuntimeError('Save '+name)
        return
    unlit=name in ('M_Sky','M_Halo','M_Display','M_Contact')
    if not unlit: output(mix,prop.MP_BASE_COLOR)
    else:
        m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        if name=='M_Sky':m.set_editor_property('is_sky',True)
    source=tex if name=='M_Display' else mix
    if name in ('M_Windows','M_Halo'):
        source=node(u.MaterialExpressionMultiply,-560,-350)
        connect(mix,source,'A');connect(tex,source,'B','A')
    glow=node(u.MaterialExpressionMultiply,-285,-120)
    connect(source,glow,'A');connect(scalar('Glow',0.,-120),glow,'B')
    output(glow,prop.MP_EMISSIVE_COLOR)
    if name in ('M_Display','M_Sky','M_Halo'):
        pass
    elif road or name in ('M_Paint','M_Tyres'):
        if border:output(blendmap(tex,neighbour,70,'A'),prop.MP_ROUGHNESS)
        else:output(tex,prop.MP_ROUGHNESS,'A')
        if name=='M_Paint':
            output(scalar('Metal',.27,220),prop.MP_METALLIC)
            output(scalar('Specular',.58,370),prop.MP_SPECULAR)
    elif name in ('M_Glass','M_VehicleGlass','M_Contact'):
        a=node(u.MaterialExpressionMultiply,-285,130)
        connect(tex,a,'A','A');connect(scalar('Opacity',.21,200),a,'B')
        if name=='M_VehicleGlass':
            fres=node(u.MaterialExpressionFresnel,-740,520)
            edge=node(u.MaterialExpressionMultiply,-410,520)
            connect(fres,edge,'A');connect(scalar('Edge',.23,400),edge,'B')
            total=node(u.MaterialExpressionAdd,-90,240)
            connect(a,total,'A');connect(edge,total,'B')
            a=total
        output(a,prop.MP_OPACITY)
    else:
        output(scalar('Rough',.66,110),prop.MP_ROUGHNESS)
        output(scalar('Metal',.04,270),prop.MP_METALLIC)
        if name=='M_Cut':output(tex,prop.MP_OPACITY_MASK,'A')
    # Materials remain usable with base colour and roughness if an engine
    # installation lacks the optional Python normal-map editor settings.
    normals={'M_Tyres':('Rubber_N',1.,1.),'M_Leather':('Nappa_N',1.,1.),'M_Frost':('Frost_N',2.,2.)}
    if name.startswith('M_Road'):normals[name]=('Lane'+name[-1]+'_N',1.,1.)
    if name in normals:
        try:
            label,sx,sy=normals[name]
            normal=load(label)
            normal.set_editor_property('srgb',False)
            normal.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP)
            lib.save_loaded_asset(normal,False)
            sampler=u.MaterialSamplerType.SAMPLERTYPE_NORMAL
            detail=node(u.MaterialExpressionTextureSample,-810,510,texture=normal,sampler_type=sampler)
            if sx!=1. or sy!=1.:
                uv=node(u.MaterialExpressionTextureCoordinate,-1050,510,u_tiling=sx,v_tiling=sy)
                connect(uv,detail,'UVs')
            if border:
                other=load('Lane'+str(target)+'_N')
                other.set_editor_property('srgb',False)
                other.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP)
                lib.save_loaded_asset(other,False)
                neighbour_normal=node(u.MaterialExpressionTextureSample,-1300,875,texture=other,sampler_type=sampler)
                normals_blend=blendmap(detail,neighbour_normal,790)
                norm=node(u.MaterialExpressionNormalize,-430,730)
                connect(normals_blend,norm,'')
                detail=norm
            output(detail,prop.MP_NORMAL)
        except Exception as error:
            if name.startswith('M_Road') or name=='M_Tyres': raise
            u.log_warning('Normal layer unavailable for '+name+' '+str(error))
    mel.recompile_material(m)
    if not lib.save_loaded_asset(m,False): raise RuntimeError('Save '+name)

def run():
    lib.make_directory(dest)
    files=sorted(src.glob('*.png'))+sorted(src.glob('*.wav'))
    if len(files)!=149: raise RuntimeError('Unpack the complete archive')
    initial=not (root/'Saved'/'assets06.ok').exists()
    for f in files:
        refresh=initial and f.stem in ('T201','T202','T203','T204','T205')
        if refresh or not lib.does_asset_exist(dest+'/'+f.stem):
            task=u.AssetImportTask()
            for k,v in dict(filename=f.as_posix(),destination_path=dest,automated=True,save=True,replace_existing=refresh).items():
                task.set_editor_property(k,v)
            tools.import_asset_tasks([task])
        asset=load(f.stem)
        # Procedural meshes have no baked streaming bounds for cockpit and road UVs.
        if f.stem in ("T201","T202","T203","T204","T205","T211","T212","T213") or f.stem.startswith("Lane"):
            asset.set_editor_property("never_stream",True)
            lib.save_loaded_asset(asset,False)
    material('M_City',u.BlendMode.BLEND_OPAQUE)
    material('M_Cut',u.BlendMode.BLEND_MASKED)
    material('M_Glass',u.BlendMode.BLEND_TRANSLUCENT)
    material('M_Leather',u.BlendMode.BLEND_OPAQUE)
    material('M_Frost',u.BlendMode.BLEND_OPAQUE)
    material('M_Display',u.BlendMode.BLEND_OPAQUE)
    for label in ('M_Paint','M_Tyres','M_Windows','M_Sky',*(f'M_Road{i}' for i in range(5))):
        material(label,u.BlendMode.BLEND_OPAQUE)
    material('M_VehicleGlass',u.BlendMode.BLEND_TRANSLUCENT)
    material('M_Contact',u.BlendMode.BLEND_TRANSLUCENT)
    material('M_Halo',u.BlendMode.BLEND_ADDITIVE)
    material('M_Spindrift',u.BlendMode.BLEND_TRANSLUCENT)
    (root/'Saved'/'assets06.ok').write_text('v6',encoding='ascii')

try: run()
except Exception:
    (root/'Saved'/'import_error.txt').write_text(traceback.format_exc(),encoding='utf8')
    raise
