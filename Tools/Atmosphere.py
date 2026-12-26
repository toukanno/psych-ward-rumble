"""Original procedural material graphs, generated locally by UE Python."""
import hashlib
import json
from pathlib import Path
import sys

# UE を起動せず、前回の保存済み成果物と一致するか高速確認する。
# 一時ファイル、保存失敗、古いスクリプトの成果物は成功扱いにしない。
def atmosphere_stamp(root):
    return root/'Saved/WardGenerated/Atmosphere-v1.json'

def atmosphere_fingerprint(root):
    paths=['Tools/Atmosphere.py','Content/M_Ward.uasset','Content/Real/WardWear.uasset']
    paths.extend(f'Content/Real/M_Ward{name}V1.uasset' for name in
                 ('Glass','Droplet','Curtain','Wear','Instanced'))
    result={}
    for path in paths:
        data=(root/path).read_bytes()
        if not data:
            raise ValueError('Empty material file: '+path)
        result[path]=hashlib.sha256(data).hexdigest()
    return result

def atmosphere_current(root):
    try:
        return json.loads(atmosphere_stamp(root).read_text(encoding='utf8'))==atmosphere_fingerprint(root)
    except (OSError,ValueError):
        return False

if __name__=='__main__' and sys.argv[1:]==['--check']:
    raise SystemExit(0 if atmosphere_current(Path(__file__).resolve().parents[1]) else 1)

import unreal as u

material_root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
material_stamp=atmosphere_stamp(material_root)
material_stamp.unlink(missing_ok=True)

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

def supports_instances(mat):
    # 編集ライブラリの照会関数がない環境でも、保存対象のフラグを直接調べる。
    check=getattr(lib,'has_material_usage',None)
    if check:
        return check(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    return mat.get_editor_property('used_with_instanced_static_meshes')

def instance_usage(mat):
    # 設定関数の戻り値に依存せず、実際のフラグを読み直して判定する。
    usage=u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES
    if supports_instances(mat):
        return False
    setter=getattr(lib,'set_base_material_usage',None)
    if setter:
        setter(mat,usage,True)
    elif hasattr(lib,'set_material_usage'):
        lib.set_material_usage(mat,usage)
    else:
        mat.set_editor_property('used_with_instanced_static_meshes',True)
    if not supports_instances(mat):
        raise RuntimeError('Instanced mesh usage was not enabled: '+str(mat))
    return True

def required_material(name,min_nodes):
    asset=u.load_asset('/Game/Real/'+name)
    if (not asset or not isinstance(asset,u.Material) or
        asset.get_path_name()!='/Game/Real/'+name+'.'+name or
        lib.get_num_material_expressions(asset)<min_nodes):
        raise RuntimeError('Missing or incomplete material /Game/Real/'+name)
    return asset

# 床・埃のインスタンス専用に複製し、共有元の /Game/M_Ward を変更しない。
instance_name='M_WardInstancedV1'
instance_path='/Game/Real/'+instance_name
new_instance=not u.EditorAssetLibrary.does_asset_exist(instance_path)
if new_instance:
    base=u.load_asset('/Game/M_Ward')
    if not base or not isinstance(base,u.Material):
        raise RuntimeError('Base material /Game/M_Ward is unavailable')
    instance_mat=u.EditorAssetLibrary.duplicate_asset('/Game/M_Ward',instance_path)
    if (not instance_mat or instance_mat==base or
        instance_mat.get_path_name()!=instance_path+'.'+instance_name):
        raise RuntimeError('Cannot duplicate /Game/M_Ward for instancing')
else:
    instance_mat=required_material(instance_name,4)
if instance_usage(instance_mat) or new_instance:
    save(instance_mat)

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
    instance_usage(mat)
    save(mat)
else:
    droplet=required_material('M_WardDropletV1',2)
    if instance_usage(droplet):
        save(droplet)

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


# 生成途中で例外が発生した場合、完了印がないため次回も検証される。
for effect,minimum in (('Glass',5),('Curtain',3),('Wear',1),('Instanced',4),('Droplet',2)):
    checked=required_material('M_Ward'+effect+'V1',minimum)
    if effect in ('Instanced','Droplet') and not supports_instances(checked):
        raise RuntimeError('Instancing usage absent after save: '+effect)
material_stamp.parent.mkdir(parents=True,exist_ok=True)
stamp_tmp=material_stamp.with_suffix('.tmp')
stamp_tmp.write_text(json.dumps(atmosphere_fingerprint(material_root),sort_keys=True),encoding='utf8')
stamp_tmp.replace(material_stamp)
