"""人物マテリアルを生成し、既存・新規の両方の構造をUEで検査する。"""
import hashlib
import json
from pathlib import Path
import struct
import sys

SCANS=(0,1,2,3,4,5,6,8,9)
GRAPHS={**{f'M_Scan{i}':3 for i in SCANS},
        **{f'M_Neck{i}':5 for i in range(3)},
        **{f'M_WardFallbackV1_{i}':9 for i in range(3)},
        **{f'M_WardFaceSeamV1_{i}':15 for i in range(6)},
        'M_Cornea':8}

def surface_stamp(root):
    return root/'Saved/WardGenerated/SurfaceStructure-v1.json'

SCAN_HISTORY='Saved/WardGenerated/ScanImports-v1.json'

def read_history(root):
    path=root/SCAN_HISTORY
    if not path.exists():return {}
    records=json.loads(path.read_text(encoding='utf8'))['scans']
    if set(records)!={f'Scan{i}' for i in SCANS}:
        raise ValueError('Incomplete texture import history')
    return records

def check_files(root,records):
    for name,row in records.items():
        for filename,key in [(f'Art/{name}.png','sourceSHA256'),(f'Content/Real/{name}.uasset','assetSHA256')]:
            if hashlib.sha256((root/filename).read_bytes()).hexdigest()!=row[key]:
                raise ValueError(f'Changed texture input: {filename}')

def surface_fingerprint(root):
    # 過去のファイルは存在だけでは検査済みにしない。既存ノードの配線・描画は別途確認。
    paths=['Tools/Surfaces.py','Tools/Portrait.py']
    paths.extend(f'Content/Real/{name}.uasset' for name in GRAPHS)
    paths.append(SCAN_HISTORY)
    result={}
    for name in paths:
        data=(root/name).read_bytes()
        if not data:raise ValueError(f'Empty material file: {name}')
        result[name]=hashlib.sha256(data).hexdigest()
    # 構造検査の完了印と取込履歴を分離。失敗後に古いスキャンを再承認しない。
    check_files(root,read_history(root))
    return {'scope':'material structure and scan history; see scan report for unavailable fields','files':result}

if __name__=='__main__' and sys.argv[1:]==['--check']:
    root=Path(__file__).resolve().parents[1]
    try:
        current=json.loads(surface_stamp(root).read_text(encoding='utf8'))==surface_fingerprint(root)
    except (OSError,ValueError,KeyError,TypeError):
        current=False
    raise SystemExit(0 if current else 1)

import unreal as u
import os
surface_root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
stamp=surface_stamp(surface_root)
stamp.unlink(missing_ok=True)
check_mode=os.environ.get('WARD_MATERIAL_CHECK','')
audit_only=check_mode in ('1','fallback')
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

def optional_read(obj,method,*args):
    # UEの版やコマンドレット実行時に未公開の照会は、推測値を入れず未取得にする。
    try:
        query=getattr(obj,method,None)
        return query(*args) if callable(query) else None
    except Exception:
        return None

def registry_hash(path):
    # AssetImportData が単一原画の FileHash を公開している場合だけ照合する。
    tags=optional_read(u.EditorAssetLibrary,'get_tag_values',path)
    if not tags:return None
    try:
        raw=next(str(value) for key,value in tags.items() if str(key)=='SourceFile')
        files=json.loads(raw)
        if not isinstance(files,list) or len(files)!=1:return None
        value=files[0]['FileHash'].lower()
        if len(value)==32 and len(bytes.fromhex(value))==16 and value!='0'*32:
            return value
    except (StopIteration,KeyError,ValueError,TypeError,AttributeError):
        pass
    return None

def texture_size(tex):
    for prefix in ('blueprint_get_size_','get_size_'):
        size=[optional_read(tex,prefix+axis) for axis in ('x','y')]
        if all(isinstance(n,int) and n>0 for n in size):
            return size
    return None

def audit_scan(i,previous):
    name=f'Scan{i}'
    path='/Game/Real/'+name
    package=surface_root/'Content/Real'/f'{name}.uasset'
    source=surface_root/'Art'/f'{name}.png'
    png=source.read_bytes()
    if len(png)<24 or png[:8]!=b'\x89PNG\r\n\x1a\n' or png[12:16]!=b'IHDR':
        raise ValueError(f'Invalid source PNG: {name}')
    size=list(struct.unpack_from('>II',png,16))
    expected=[1254,1254] if i<3 else [2172,724] if i<5 else [1774,887]
    if size!=expected:raise ValueError(f'Wrong source dimensions: {name} {size} != {expected}')
    source_hash=hashlib.sha256(png).hexdigest()
    new=not u.EditorAssetLibrary.does_asset_exist(path)
    if new:
        if audit_only or package.exists():
            raise RuntimeError(f'Missing or unregistered texture, refusing to overwrite: {path}')
        task=u.AssetImportTask()
        task.filename=str(source)
        task.destination_path='/Game/Real'
        task.automated=True
        task.replace_existing=False
        task.save=False
        tools.import_asset_tasks([task])
    tex=u.load_asset(path)
    kind=getattr(u,'Texture2D',None)
    if not tex or (kind and not isinstance(tex,kind)) or tex.get_path_name()!=path+'.'+name:
        raise RuntimeError(f'Invalid texture or redirector: {path}')
    if new:
        tex.set_editor_property('never_stream',True)
        tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
        save_surface(tex)
    if package.stat().st_size==0:raise RuntimeError(f'Empty texture package: {name}')
    asset_hash=hashlib.sha256(package.read_bytes()).hexdigest()
    registered=registry_hash(path)
    if registered:
        # UEの取込メタデータとの互換用。履歴自体にはSHA-256を使用する。
        if registered!=hashlib.md5(png,usedforsecurity=False).hexdigest():
            raise RuntimeError(f'Stale texture: reimport {source.name} in UE')
        origin='registry-hash'
    elif new:
        origin='imported'
    elif previous and previous['assetSHA256']==asset_hash:
        if previous['sourceSHA256']!=source_hash:
            raise RuntimeError(f'Changed source without matching UE import data: {source.name}')
        origin=previous['origin']
    else:
        # 履歴のない既存資産は保持する。寸法一致だけで原画との一致とはみなさない。
        origin='unverified-existing'
    observed=texture_size(tex)
    if observed and observed!=size:
        raise RuntimeError(f'Texture dimensions differ: {name} {observed} != {size}')
    never=optional_read(tex,'get_editor_property','never_stream')
    if never is False:raise RuntimeError(f'Unexpected never_stream=False on {name}')
    compression=optional_read(tex,'get_editor_property','compression_settings')
    return dict(sourceSHA256=source_hash,assetSHA256=asset_hash,origin=origin,
                sourceSize=size,editorSize=observed,neverStream=never,
                compression=None if compression is None else str(compression))

history=read_history(surface_root)
scans={f'Scan{i}':audit_scan(i,history.get(f'Scan{i}')) for i in SCANS}
for i in (() if audit_only else SCANS):
    name='Scan'+str(i)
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
for i in (() if check_mode=='1' else range(3)):
    # 一体型の代替モデル専用。反対面のUVを独立してサンプルし、背景を横切るUV補間を避ける。
    name=f'M_WardFallbackV1_{i}'
    if u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+name):continue
    if (surface_root/'Content/Real'/f'{name}.uasset').exists():
        raise RuntimeError('Refusing to overwrite unregistered material '+name)
    mat=tools.create_asset(name,'/Game/Real',u.Material,u.MaterialFactoryNew())
    if not mat:raise RuntimeError('Cannot create '+name)
    mat.set_editor_property('two_sided',True)
    tex=u.load_asset(f'/Game/Real/Scan{i}')
    if not tex:raise RuntimeError(f'Missing fallback scan {i}')
    mix=node(u.MaterialExpressionLinearInterpolate,790,0)
    for channel,pin in enumerate(('A','B')):
        uv=node(u.MaterialExpressionTextureCoordinate,1380,channel*320)
        uv.set_editor_property('coordinate_index',channel)
        sample=node(u.MaterialExpressionTextureSample,1110,channel*320)
        sample.texture=tex
        wire(uv,'',sample,'UVs')
        wire(sample,'RGB',mix,pin)
    tint=node(u.MaterialExpressionVertexColor,1050,680)
    wire(tint,'A',mix,'Alpha')
    color=node(u.MaterialExpressionMultiply,520,0)
    wire(mix,'',color,'A')
    wire(tint,'',color,'B')
    output(color,'',u.MaterialProperty.MP_BASE_COLOR)
    gain=node(u.MaterialExpressionMultiply,250,150)
    gain.set_editor_property('const_b',.17)
    wire(color,'',gain,'A')
    output(gain,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    rough=node(u.MaterialExpressionConstant,250,350)
    rough.set_editor_property('r',.74)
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
report={'scans':scans,'cookedTexturesInspected':False,
        'sourceMatchVerified':all(row['origin']!='unverified-existing' for row in scans.values()),
        'editorSettingsComplete':all(None not in (row['editorSize'],row['neverStream'],row['compression'])
                                     for row in scans.values())}
history_file=surface_root/SCAN_HISTORY
history_tmp=history_file.with_suffix('.tmp')
check_files(surface_root,scans)
history_tmp.write_text(json.dumps(report,indent=2,sort_keys=True),encoding='utf8')
history_tmp.replace(history_file)
temp=stamp.with_suffix('.tmp')
temp.write_text(json.dumps(surface_fingerprint(surface_root),sort_keys=True),encoding='utf8')
temp.replace(stamp)
