"""Original procedural material graphs, generated locally by UE Python."""
import unreal as u

tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.MaterialEditingLibrary

def material(name, translucent=False):
    if u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+name):
        return None
    mat=tools.create_asset(name,'/Game/Real',u.Material,u.MaterialFactoryNew())
    if not mat:raise RuntimeError(name)
    mat.set_editor_property('two_sided',True)
    if translucent:
        mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    return mat

def node(mat,kind,x,y):
    return lib.create_material_expression(mat,kind,x,y)

def scalar(mat,value,x,y):
    n=node(mat,u.MaterialExpressionConstant,x,y)
    n.set_editor_property('r',value)
    return n

def color(mat,value,x,y):
    n=node(mat,u.MaterialExpressionConstant3Vector,x,y)
    n.set_editor_property('constant',u.LinearColor(*value,1.))
    return n

def connect(a,b,pin):
    if not lib.connect_material_expressions(a,'',b,pin):raise RuntimeError(pin)

def prop(a,p):
    if not lib.connect_material_property(a,'',p):raise RuntimeError(str(p))

def save(mat):
    lib.recompile_material(mat)
    if not u.EditorAssetLibrary.save_loaded_asset(mat):raise RuntimeError(str(mat))

# A thin Fresnel sheen over existing photographic window art, not a replacement exterior.
mat=material('M_WardGlassV1',True)
if mat:
    fresnel=node(mat,u.MaterialExpressionFresnel,-700,20)
    strength=node(mat,u.MaterialExpressionMultiply,-480,20)
    strength.set_editor_property('const_b',.12)
    connect(fresnel,strength,'A')
    haze=node(mat,u.MaterialExpressionScalarParameter,-700,180)
    haze.set_editor_property('parameter_name','Haze')
    haze.set_editor_property('default_value',.025)
    opacity=node(mat,u.MaterialExpressionAdd,-280,100)
    connect(strength,opacity,'A')
    connect(haze,opacity,'B')
    prop(opacity,u.MaterialProperty.MP_OPACITY)
    prop(color(mat,(.16,.24,.29),-280,-80),u.MaterialProperty.MP_EMISSIVE_COLOR)
    save(mat)

mat=material('M_WardDropletV1',True)
if mat:
    prop(color(mat,(.22,.31,.38),-320,-100),u.MaterialProperty.MP_EMISSIVE_COLOR)
    prop(scalar(mat,.38,-320,100),u.MaterialProperty.MP_OPACITY)
    save(mat)

# Curtains remain opaque for the existing private-room event.
mat=material('M_WardCurtainV1')
if mat:
    paint=node(mat,u.MaterialExpressionVectorParameter,-600,0)
    paint.set_editor_property('parameter_name','Paint')
    paint.set_editor_property('default_value',u.LinearColor(.20,.35,.40,1))
    prop(paint,u.MaterialProperty.MP_BASE_COLOR)
    glow=node(mat,u.MaterialExpressionMultiply,-300,100)
    glow.set_editor_property('const_b',.12)
    connect(paint,glow,'A')
    prop(glow,u.MaterialProperty.MP_EMISSIVE_COLOR)
    prop(scalar(mat,.86,-300,220),u.MaterialProperty.MP_ROUGHNESS)
    save(mat)

# Original procedural dirt/scuff mask; backed by the existing wall paint.
if not u.EditorAssetLibrary.does_asset_exist('/Game/Real/WardWear'):
    import os, sys
    sys.path.insert(0,os.path.join(u.Paths.project_dir(),'Tools'))
    from WearTexture import write
    source=write(os.path.join(u.Paths.project_saved_dir(),'WardGenerated','WardWear.png'))
    task=u.AssetImportTask()
    task.filename=str(source)
    task.destination_path='/Game/Real'
    task.automated=True
    task.replace_existing=True
    task.save=True
    tools.import_asset_tasks([task])
tex=u.load_asset('/Game/Real/WardWear')
if not tex:raise RuntimeError('WardWear import failed')
mat=material('M_WardWearV1',True)
if mat:
    sample=node(mat,u.MaterialExpressionTextureSample,-360,0)
    sample.texture=tex
    if not lib.connect_material_property(sample,'RGB',u.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError('WardWear color')
    if not lib.connect_material_property(sample,'A',u.MaterialProperty.MP_OPACITY):
        raise RuntimeError('WardWear opacity')
    save(mat)
