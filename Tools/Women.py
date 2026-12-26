"""キャラクター用の顔原画とマテリアルだけを生成する。既存の頭部・制服は読み取り専用。"""
import hashlib
import json
from pathlib import Path
import struct
import sys


FOLDER='/Game/Real'
ATLASES=('WardWomenV1','WardMenV1','WardMenV2')
SCANS=tuple(f'Scan{i}' for i in range(3))
BODIES=tuple(f'M_WardWomenBodyV1_{i}' for i in range(3))
FACE='M_WardWomenFaceV1'
GRAPHS={**dict.fromkeys(BODIES,21),FACE:17}
STAMP='Saved/WardGenerated/Women-v1.json'


def source(name):
    return f'Art/{name}.png'


def history_path(name):
    return f'Saved/WardGenerated/{name}-import.json'


def package(name):
    return f'Content/Real/{name}.uasset'


def digest(path):
    data=path.read_bytes()
    if not data:raise ValueError(f'Empty file: {path.name}')
    return hashlib.sha256(data).hexdigest()


def fingerprint(root):
    inputs=['Tools/Women.py']
    for name in ATLASES:inputs.extend((source(name),history_path(name)))
    inputs.extend(package(name) for name in (*SCANS,*ATLASES,*GRAPHS))
    return {name:digest(root/name) for name in inputs}


def write_record(path,record):
    path.parent.mkdir(parents=True,exist_ok=True)
    tmp=path.with_suffix('.tmp')
    tmp.write_text(json.dumps(record,sort_keys=True,indent=2),encoding='utf8')
    tmp.replace(path)


if __name__=='__main__' and sys.argv[1:]==['--check']:
    root=Path(__file__).resolve().parents[1]
    try:
        current=json.loads((root/STAMP).read_text(encoding='utf8'))==fingerprint(root)
    except (OSError,ValueError):
        current=False
    raise SystemExit(0 if current else 1)


import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
stamp=root/STAMP
stamp.unlink(missing_ok=True)
lib=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()


def exists(name):
    if u.EditorAssetLibrary.does_asset_exist(f'{FOLDER}/{name}'):return True
    if (root/package(name)).exists():
        raise RuntimeError(f'Refusing to overwrite unregistered asset: {name}')
    return False


def require(name,kind):
    obj=u.load_asset(f'{FOLDER}/{name}')
    if not isinstance(obj,kind) or obj.get_path_name()!=f'{FOLDER}/{name}.{name}':
        raise RuntimeError(f'Missing, invalid or redirected asset: {name}')
    return obj


def save(obj):
    if not u.EditorAssetLibrary.save_loaded_asset(obj):
        raise RuntimeError(f'Cannot save {obj.get_path_name()}')


def import_hash(name):
    # UEの版・実行モードによりAssetRegistryが読めない場合はローカル取込履歴を使う。
    try:
        tags=u.EditorAssetLibrary.get_tag_values(f'{FOLDER}/{name}')
        raw=next(str(v) for k,v in tags.items() if str(k)=='SourceFile')
        files=json.loads(raw)
        if not isinstance(files,list) or len(files)!=1:return None
        value=files[0]['FileHash'].lower()
        if len(value)==32 and len(bytes.fromhex(value))==16 and value!='0'*32:return value
    except (AttributeError,RuntimeError,TypeError,KeyError,ValueError,StopIteration):
        pass
    return None


def read_atlas(name):
    path=source(name)
    png=(root/path).read_bytes()
    if len(png)<26 or png[:8]!=b'\x89PNG\r\n\x1a\n' or png[12:16]!=b'IHDR':
        raise ValueError(f'Invalid PNG: {path}')
    w,h=struct.unpack_from('>II',png,16)
    if w!=h or w<1024 or png[25]!=2 or (name==ATLASES[0] and w!=1254):
        raise ValueError(f'Wrong RGB atlas dimensions or format: {path}')
    return w,png


def artwork(name,w,png):
    path=source(name)
    source_hash=hashlib.sha256(png).hexdigest()
    history=root/history_path(name)
    new=not exists(name)
    if new:
        task=u.AssetImportTask()
        task.filename=str(root/path)
        task.destination_path=FOLDER
        task.automated=True
        task.replace_existing=False
        task.save=False
        tools.import_asset_tasks([task])
    tex=require(name,u.Texture2D)
    if new:
        tex.set_editor_property('never_stream',True)
        tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_EDITOR_ICON)
        save(tex)
    for axis in ('x','y'):
        query=getattr(tex,'blueprint_get_size_'+axis,None)
        if callable(query):
            size=query()
            if isinstance(size,int) and size>0 and size!=w:
                raise RuntimeError(f'Unexpected dimensions: {name}')
    record={'sourceSHA256':source_hash,'assetSHA256':digest(root/package(name))}
    registered=import_hash(name)
    if registered:
        if registered!=hashlib.md5(png,usedforsecurity=False).hexdigest():
            raise RuntimeError(f'Stale texture: reimport {path} in UE')
    elif not new:
        if not history.is_file() or json.loads(history.read_text(encoding='utf8'))!=record:
            raise RuntimeError(f'Cannot verify existing {name}: check the source and reimport in UE')
    if digest(root/path)!=source_hash:raise RuntimeError('Artwork changed during import')
    # 後続のグラフ作成が失敗しても取込の記録は残し、再実行時に再取込しない。
    write_record(history,record)
    return tex


def generate(name,scan,portrait,back):
    if exists(name):return
    mat=tools.create_asset(name,FOLDER,u.Material,u.MaterialFactoryNew())
    if not mat:raise RuntimeError('Cannot create '+name)
    mat.set_editor_property('two_sided',True)
    mat.set_editor_property('blend_mode',u.BlendMode.BLEND_OPAQUE)

    def node(kind,x,y):
        n=lib.create_material_expression(mat,kind,-x,y)
        if not n:raise RuntimeError(f'Cannot create {kind} on {name}')
        return n

    def connect(source,dest,pin):
        expr,out=source
        if not lib.connect_material_expressions(expr,out,dest,pin):
            raise RuntimeError(f'Cannot connect {out} to {pin} on {name}')

    def output(expr,prop):
        if not lib.connect_material_property(expr,'',prop):
            raise RuntimeError(f'Cannot connect {prop} on {name}')

    coordinates={}
    def coord(index,y):
        if index in coordinates:return coordinates[index]
        uv=node(u.MaterialExpressionTextureCoordinate,1680,y)
        uv.set_editor_property('coordinate_index',index)
        coordinates[index]=(uv,'')
        return coordinates[index]

    def sample(tex,index,y,parameter=None):
        if parameter:
            n=node(u.MaterialExpressionTextureSampleParameter2D,1390,y)
            n.set_editor_property('parameter_name',parameter)
        else:
            n=node(u.MaterialExpressionTextureSample,1390,y)
        n.texture=tex
        connect(coord(index,y),n,'UVs')
        return n,'RGB'

    def mix(a,b,alpha,x,y):
        n=node(u.MaterialExpressionLinearInterpolate,x,y)
        connect(a,n,'A')
        connect(b,n,'B')
        connect(alpha,n,'Alpha')
        return n,''

    def tint(color,channel):
        n=node(u.MaterialExpressionMultiply,810,80)
        connect(color,n,'A')
        connect((vertex,channel),n,'B')
        return n,''

    def mask(source,component,x,y):
        n=node(u.MaterialExpressionComponentMask,x,y)
        for channel in 'rgba':n.set_editor_property(channel,channel==component)
        connect(source,n,'')
        return n,''

    def head_color(front_uv,side_uv,back_weight,side_weight):
        # 後頭部は横顔の端を引き伸ばさず、対応するスキャンの背面を参照する。
        front=sample(portrait,front_uv,680,'WardPortraitAtlas')
        rear=sample(back,front_uv,1020,'WardBackTexture')
        side=sample(portrait,side_uv,1360,'WardPortraitAtlas')
        axis=mix(front,rear,back_weight,1020,790)
        return mix(axis,side,side_weight,730,1000)

    vertex=node(u.MaterialExpressionVertexColor,1060,390)
    if name==FACE:
        # UV3.xは側面、UV3.yは後頭部の混合率。頂点RGBは襟だけに掛ける。
        weights=coord(3,1740)
        head=head_color(0,2,mask(weights,'g',1120,1650),mask(weights,'r',1120,1830))
        collar=tint(sample(scan,1,0,'WardCollarTexture'),'')
        color,_=mix(head,collar,(vertex,'A'),520,220)
    else:
        # 一体型の頭部と制服。前後の画像を個別に読み、背景を横切るUV補間を避ける。
        uniform=mix(sample(scan,0,0),sample(scan,1,340),(vertex,'A'),1070,0)
        # 前後は別メッシュでUV2.xが正面<.40、後頭部>.55。頂点Rは胴の明度に残す。
        x=mask(coord(2,680),'r',1650,1710)
        offset=node(u.MaterialExpressionSubtract,1420,1710)
        offset.set_editor_property('const_b',.42)
        connect(x,offset,'A')
        scale=node(u.MaterialExpressionMultiply,1200,1710)
        scale.set_editor_property('const_b',10.)
        connect((offset,''),scale,'A')
        rear=node(u.MaterialExpressionSaturate,990,1710)
        connect((scale,''),rear,'')
        head=head_color(2,3,(rear,''),(vertex,'G'))
        color,_=mix(tint(uniform,'R'),head,(vertex,'B'),520,220)
    output(color,u.MaterialProperty.MP_BASE_COLOR)
    gain=node(u.MaterialExpressionMultiply,240,330)
    gain.set_editor_property('const_b',.17)
    connect((color,''),gain,'A')
    output(gain,u.MaterialProperty.MP_EMISSIVE_COLOR)
    rough=node(u.MaterialExpressionConstant,240,560)
    rough.set_editor_property('r',.74)
    output(rough,u.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    save(mat)


# 原画の不足・未登録の同名ファイルを取込開始前に検査。制服画像は一切作り直さない。
sources={name:read_atlas(name) for name in ATLASES}
for name in (*ATLASES,*GRAPHS):exists(name)
scans=[require(name,u.Texture2D) for name in SCANS]
portraits=[artwork(name,*sources[name]) for name in ATLASES]
portrait=portraits[0]
for name,scan in zip(BODIES,scans):generate(name,scan,portrait,scans[0])
generate(FACE,scans[0],portrait,scans[0])
for name,minimum in GRAPHS.items():
    mat=require(name,u.Material)
    if (lib.get_num_material_expressions(mat)<minimum or not mat.get_editor_property('two_sided')
            or mat.get_editor_property('blend_mode')!=u.BlendMode.BLEND_OPAQUE):
        raise RuntimeError('Incomplete or incompatible material: '+name)
result=fingerprint(root)
for name in ATLASES:
    record=json.loads((root/history_path(name)).read_text(encoding='utf8'))
    if result[source(name)]!=record['sourceSHA256'] or result[package(name)]!=record['assetSHA256']:
        raise RuntimeError(f'Artwork or texture changed during material generation: {name}')
write_record(stamp,result)
