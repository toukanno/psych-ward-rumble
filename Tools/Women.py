"""一体型の予備モデルだけを生成する。原画の取込はSurfaces.py、通常リグはPortrait.pyが担当。"""
from pathlib import Path
import unreal as u

FOLDER='/Game/Real'
BODIES=tuple(f'M_WardWomenBodyV1_{i}' for i in range(3))
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.MaterialEditingLibrary
packages=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Content/Real'


def require(name,kind):
    obj=u.load_asset(f'{FOLDER}/{name}')
    if not isinstance(obj,kind) or obj.get_path_name()!=f'{FOLDER}/{name}.{name}':
        raise RuntimeError(f'Missing, invalid or redirected asset: {name}')
    return obj


def validate(mat):
    if (lib.get_num_material_expressions(mat)<21 or not mat.get_editor_property('two_sided')
            or mat.get_editor_property('blend_mode')!=u.BlendMode.BLEND_OPAQUE):
        raise RuntimeError('Incomplete or incompatible material: '+mat.get_path_name())


def generate(name,scan):
    mat=tools.create_asset(name,FOLDER,u.Material,u.MaterialFactoryNew())
    if not mat:raise RuntimeError('Cannot create '+name)
    mat.set_editor_property('two_sided',True)
    mat.set_editor_property('blend_mode',u.BlendMode.BLEND_OPAQUE)

    def node(kind,x,y):
        n=lib.create_material_expression(mat,kind,-x,y)
        if not n:raise RuntimeError(f'Cannot create {kind} on {name}')
        return n

    def connect(source,dest,pin):
        if not lib.connect_material_expressions(*source,dest,pin):
            raise RuntimeError(f'Cannot connect {pin} on {name}')

    def output(expr,prop):
        if not lib.connect_material_property(expr,'',prop):
            raise RuntimeError(f'Cannot connect {prop} on {name}')

    def sample(texture,index,y,parameter=None):
        kind=u.MaterialExpressionTextureSampleParameter2D if parameter else u.MaterialExpressionTextureSample
        n=node(kind,1390,y)
        if parameter:n.set_editor_property('parameter_name',parameter)
        n.texture=texture
        connect((uv[index],''),n,'UVs')
        return n,'RGB'

    def mix(a,b,alpha,x,y):
        n=node(u.MaterialExpressionLinearInterpolate,x,y)
        connect(a,n,'A')
        connect(b,n,'B')
        connect(alpha,n,'Alpha')
        return n,''

    uv=[node(u.MaterialExpressionTextureCoordinate,1680,y) for y in (0,340,680,1360)]
    for i,coord in enumerate(uv):coord.set_editor_property('coordinate_index',i)
    vertex=node(u.MaterialExpressionVertexColor,1060,390)
    # 制服の側面はUVを直接補間せず、両面の色を混ぜて背景色の混入を避ける。
    uniform=mix(sample(scan,0,0),sample(scan,1,340),(vertex,'A'),1070,0)
    tint=node(u.MaterialExpressionMultiply,810,80)
    connect(uniform,tint,'A')
    connect((vertex,'R'),tint,'B')

    # 通常リグと同じ前後の判定式を、一体型ではUV2.xに適用する。
    x=node(u.MaterialExpressionComponentMask,1650,1710)
    for channel in 'rgba':x.set_editor_property(channel,channel=='r')
    connect((uv[2],''),x,'')
    offset=node(u.MaterialExpressionSubtract,1420,1710)
    offset.set_editor_property('const_b',.42)
    connect((x,''),offset,'A')
    scale=node(u.MaterialExpressionMultiply,1200,1710)
    scale.set_editor_property('const_b',10.)
    connect((offset,''),scale,'A')
    rear=node(u.MaterialExpressionSaturate,990,1710)
    connect((scale,''),rear,'')
    front=sample(textures['WardWomenV1'],2,680,'WardPortraitAtlas')
    back=sample(textures['Scan0'],2,1020,'WardBackTexture')
    side=sample(textures['WardWomenV1'],3,1360,'WardPortraitAtlas')
    axis=mix(front,back,(rear,''),1020,790)
    head=mix(axis,side,(vertex,'G'),730,1000)
    color=mix((tint,''),head,(vertex,'B'),520,220)
    output(color[0],u.MaterialProperty.MP_BASE_COLOR)
    gain=node(u.MaterialExpressionMultiply,240,330)
    gain.set_editor_property('const_b',.17)
    connect(color,gain,'A')
    output(gain,u.MaterialProperty.MP_EMISSIVE_COLOR)
    rough=node(u.MaterialExpressionConstant,240,560)
    rough.set_editor_property('r',.74)
    output(rough,u.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    validate(mat)
    if not u.EditorAssetLibrary.save_loaded_asset(mat,False):
        raise RuntimeError('Cannot save '+name)


# ランタイムで切り替える6人の画像も含め、依存素材をすべて確認してから不足分だけを作成。
required=('WardMenV1','WardMenV2','WardWomenV1','Scan0','Scan1','Scan2','Scan5','Scan6','Scan8','Scan9')
textures={name:require(name,u.Texture2D) for name in required}
missing=[]
for i,name in enumerate(BODIES):
    if u.EditorAssetLibrary.does_asset_exist(f'{FOLDER}/{name}'):
        validate(require(name,u.Material))
    elif (packages/f'{name}.uasset').exists():
        raise RuntimeError('Refusing to overwrite unregistered asset: '+name)
    else:
        missing.append((name,textures[f'Scan{i}']))
for name,scan in missing:generate(name,scan)
