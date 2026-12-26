import unreal as u
import os
from pathlib import Path
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.MaterialEditingLibrary
def node(kind,x,y):return lib.create_material_expression(mat,kind,-x,y)
def import_texture(name):
    path = '/Game/Real/' + name
    if not u.EditorAssetLibrary.does_asset_exist(path):
        task=u.AssetImportTask()
        task.filename=os.path.abspath(os.path.join(u.Paths.project_dir(),'Art',name+'.png'))
        task.destination_path='/Game/Real'
        task.automated=True
        task.replace_existing=True
        task.save=False
        tools.import_asset_tasks([task])
        tex=u.load_asset(path)
        if not tex:raise RuntimeError('Import failed '+name)
        tex.set_editor_property('never_stream',True)
        tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
        if not u.EditorAssetLibrary.save_loaded_asset(tex, False):
            raise RuntimeError('Cannot save texture ' + name)
    else:
        tex = u.load_asset(path)
        if not tex:raise RuntimeError('Missing texture '+name)
    return tex

# 横顔用のアトラスは顔のマテリアルから直接参照する。
for name in ('WardMenV1', 'WardMenV2', 'WardWomenV1'):
    import_texture(name)
for i in [0,1,2,3,4,5,6,8,9]:
    name='Scan'+str(i)
    tex=import_texture(name)
    if u.EditorAssetLibrary.does_asset_exist('/Game/Real/M_'+name):continue
    mat=tools.create_asset('M_'+name,'/Game/Real',u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)

    src=node(u.MaterialExpressionTextureSample,800,0)
    src.texture=tex
    lib.connect_material_property(src,'RGB',u.MaterialProperty.MP_BASE_COLOR)
    gain=node(u.MaterialExpressionMultiply,350,150)
    gain.set_editor_property('const_b',0.17 if i not in (3,4) else 0.32 if i==3 else 0.76)
    lib.connect_material_expressions(src,'RGB',gain,'A')
    lib.connect_material_property(gain,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    rough=node(u.MaterialExpressionConstant,350,350)
    rough.set_editor_property('r',0.74)
    lib.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    u.EditorAssetLibrary.save_loaded_asset(mat)
scripts = Path(u.Paths.project_dir()) / 'Tools'
exec((scripts / 'Head.py').read_text(encoding='utf8'))
for i,blend in [(j,b) for j in range(3) for b in (False,True)]:
    name=('M_WardCollarV2_' if blend else 'M_Neck')+str(i)
    if u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+name):continue
    mat=tools.create_asset(name,'/Game/Real',u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)
    src=node(u.MaterialExpressionTextureSample,800,0)
    src.texture=u.load_asset('/Game/Real/Scan'+str(i))
    tint=node(u.MaterialExpressionVertexColor,800,380)
    color=node(u.MaterialExpressionMultiply,520,0)
    if blend:
        # UV0/1 are separate islands. Interpolating their coordinates crosses the scan background.
        rear=node(u.MaterialExpressionTextureSample,1100,-340)
        rear.texture=src.texture
        uv=node(u.MaterialExpressionTextureCoordinate,1380,-340)
        uv.set_editor_property('coordinate_index',1)
        mix=node(u.MaterialExpressionLinearInterpolate,680,-260)
        for a,pin,b,slot in [(uv,'',rear,'UVs'),(src,'RGB',mix,'A'),(rear,'RGB',mix,'B'),
                             (tint,'A',mix,'Alpha'),(mix,'',color,'A')]:
            if not lib.connect_material_expressions(a,pin,b,slot):
                raise RuntimeError(f'Cannot connect {slot} on {name}')
    else:
        lib.connect_material_expressions(src,'RGB',color,'A')
    lib.connect_material_expressions(tint,'',color,'B')
    lib.connect_material_property(color,'',u.MaterialProperty.MP_BASE_COLOR)
    gain=node(u.MaterialExpressionMultiply,250,150)
    gain.set_editor_property('const_b',0.17)
    lib.connect_material_expressions(color,'',gain,'A')
    lib.connect_material_property(gain,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    rough=node(u.MaterialExpressionConstant,250,350)
    rough.set_editor_property('r',0.74)
    lib.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    u.EditorAssetLibrary.save_loaded_asset(mat)
exec((scripts / 'Portrait.py').read_text(encoding='utf8'))
exec((scripts / 'Atmosphere.py').read_text(encoding='utf8'))
