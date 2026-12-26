import unreal as u
import os
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.MaterialEditingLibrary
def node(kind,x,y):return lib.create_material_expression(mat,kind,-x,y)
for i in [0,1,2,3,4,5,6,8,9]:
    name='Scan'+str(i)
    if not u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+name):
        task=u.AssetImportTask()
        task.filename=os.path.abspath(os.path.join(u.Paths.project_dir(),'Art',name+'.png'))
        task.destination_path='/Game/Real'
        task.automated=True
        task.replace_existing=True
        task.save=True
        tools.import_asset_tasks([task])
        tex=u.load_asset('/Game/Real/'+name)
        if not tex:raise RuntimeError('Import failed '+name)
        tex.set_editor_property('never_stream',True)
        tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
        u.EditorAssetLibrary.save_loaded_asset(tex)
    if not u.load_asset('/Game/Real/'+name):raise RuntimeError('Missing scan '+name)
    if u.EditorAssetLibrary.does_asset_exist('/Game/Real/M_'+name):continue
    tex=u.load_asset('/Game/Real/'+name)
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
exec(open(os.path.join(u.Paths.project_dir(),'Tools','Head.py'),encoding='utf8').read())
for i in range(3):
    name='M_Neck'+str(i)
    if u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+name):continue
    mat=tools.create_asset(name,'/Game/Real',u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('two_sided',True)
    src=node(u.MaterialExpressionTextureSample,800,0)
    src.texture=u.load_asset('/Game/Real/Scan'+str(i))
    tint=node(u.MaterialExpressionVertexColor,800,380)
    color=node(u.MaterialExpressionMultiply,520,0)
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
exec(open(os.path.join(u.Paths.project_dir(),'Tools','Portrait.py'),encoding='utf8').read())
exec(open(os.path.join(u.Paths.project_dir(),'Tools','Atmosphere.py'),encoding='utf8').read())
