"""人物マテリアルを生成し、既存・新規の両方の構造をUEで検査する。"""
import hashlib
import json
from pathlib import Path
import sys

SCANS=(0,1,2,3,4,5,6,8,9)
GRAPHS={**{f'M_Scan{i}':3 for i in SCANS},
        **{f'M_Neck{i}':5 for i in range(3)},
        **{f'M_WardFaceSeamV1_{i}':15 for i in range(6)},
        'M_Cornea':8}

def surface_stamp(root):
    return root/'Saved/WardGenerated/SurfaceStructure-v1.json'

def surface_fingerprint(root):
    # 過去のファイルは存在だけでは検査済みにしない。既存ノードの配線・描画は別途確認。
    paths=['Tools/Surfaces.py','Tools/Portrait.py']
    paths.extend(f'Content/Real/{name}.uasset' for name in GRAPHS)
    result={}
    for name in paths:
        data=(root/name).read_bytes()
        if not data:raise ValueError(f'Empty material file: {name}')
        result[name]=hashlib.sha256(data).hexdigest()
    return {'scope':'material type, path and minimum node count','files':result}

if __name__=='__main__' and sys.argv[1:]==['--check']:
    root=Path(__file__).resolve().parents[1]
    try:
        current=json.loads(surface_stamp(root).read_text(encoding='utf8'))==surface_fingerprint(root)
    except (OSError,ValueError):
        current=False
    raise SystemExit(0 if current else 1)

import unreal as u
import os
surface_root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
stamp=surface_stamp(surface_root)
stamp.unlink(missing_ok=True)
audit_only=os.environ.get('WARD_MATERIAL_CHECK')=='1'
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.MaterialEditingLibrary
def node(kind,x,y):
    expr=lib.create_material_expression(mat,kind,-x,y)
    if not expr:raise RuntimeError(f'Cannot create {kind} on {mat}')
    return expr
def wire(src,pin,dst,slot):
    if not lib.connect_material_expressions(src,pin,dst,slot):
        raise RuntimeError(f'Cannot connect {slot} on {mat}')
def output(expr,pin,prop):
    if not lib.connect_material_property(expr,pin,prop):
        raise RuntimeError(f'Cannot connect {prop} on {mat}')
def save_surface(asset):
    if not u.EditorAssetLibrary.save_loaded_asset(asset):raise RuntimeError(f'Cannot save {asset}')
def run_tool(name):
    # 個別ツールが定義するmat、lib等を現在の処理から隔離する。
    path=surface_root/'Tools'/name
    exec(compile(path.read_text(encoding='utf8'),str(path),'exec'),
         {'__name__':'__ward_surface__','__file__':str(path)})

for i in (() if audit_only else SCANS):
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
        save_surface(tex)
    if not u.load_asset('/Game/Real/'+name):raise RuntimeError('Missing scan '+name)
    if u.EditorAssetLibrary.does_asset_exist('/Game/Real/M_'+name):continue
    tex=u.load_asset('/Game/Real/'+name)
    mat=tools.create_asset('M_'+name,'/Game/Real',u.Material,u.MaterialFactoryNew())
    if not mat:raise RuntimeError('Cannot create M_'+name)
    mat.set_editor_property('two_sided',True)

    src=node(u.MaterialExpressionTextureSample,800,0)
    src.texture=tex
    output(src,'RGB',u.MaterialProperty.MP_BASE_COLOR)
    gain=node(u.MaterialExpressionMultiply,350,150)
    gain.set_editor_property('const_b',0.17 if i not in (3,4) else 0.32 if i==3 else 0.76)
    wire(src,'RGB',gain,'A')
    output(gain,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    rough=node(u.MaterialExpressionConstant,350,350)
    rough.set_editor_property('r',0.74)
    output(rough,'',u.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    save_surface(mat)
if not audit_only:
    run_tool('Head.py')
for i in (() if audit_only else range(3)):
    name='M_Neck'+str(i)
    if u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+name):continue
    mat=tools.create_asset(name,'/Game/Real',u.Material,u.MaterialFactoryNew())
    if not mat:raise RuntimeError('Cannot create '+name)
    mat.set_editor_property('two_sided',True)
    src=node(u.MaterialExpressionTextureSample,800,0)
    src.texture=u.load_asset('/Game/Real/Scan'+str(i))
    tint=node(u.MaterialExpressionVertexColor,800,380)
    color=node(u.MaterialExpressionMultiply,520,0)
    wire(src,'RGB',color,'A')
    wire(tint,'',color,'B')
    output(color,'',u.MaterialProperty.MP_BASE_COLOR)
    gain=node(u.MaterialExpressionMultiply,250,150)
    gain.set_editor_property('const_b',0.17)
    wire(color,'',gain,'A')
    output(gain,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    rough=node(u.MaterialExpressionConstant,250,350)
    rough.set_editor_property('r',0.74)
    output(rough,'',u.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    save_surface(mat)
if not audit_only:
    run_tool('Portrait.py')
    run_tool('Atmosphere.py')

for name,minimum in GRAPHS.items():
    path='/Game/Real/'+name
    material=u.load_asset(path)
    if (not isinstance(material,u.Material) or material.get_path_name()!=path+'.'+name
            or lib.get_num_material_expressions(material)<minimum):
        raise RuntimeError('Missing or incomplete Ward material '+path)
stamp.parent.mkdir(parents=True,exist_ok=True)
temp=stamp.with_suffix('.tmp')
temp.write_text(json.dumps(surface_fingerprint(surface_root),sort_keys=True),encoding='utf8')
temp.replace(stamp)
