import unreal as u,os
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.MaterialEditingLibrary
def node(cls,x,y):
    expr=lib.create_material_expression(mat,cls,-x,y)
    if not expr:raise RuntimeError(f'Cannot create {cls} on {mat}')
    return expr
def output(expr,pin,prop):
    if not lib.connect_material_property(expr,pin,prop):
        raise RuntimeError(f'Cannot connect {prop} on {mat}')
def scalar(v,prop,y):
    val=node(u.MaterialExpressionConstant,240,y)
    val.set_editor_property('r',v)
    output(val,'',prop)
def save():
    lib.recompile_material(mat)
    if not u.EditorAssetLibrary.save_loaded_asset(mat):raise RuntimeError(f'Cannot save {mat}')
with open(os.path.join(u.Paths.project_dir(),'Tools','Groom.py'),encoding='utf8') as groom:
    exec(groom.read())
def sample(texture,x,y):
    t=node(u.MaterialExpressionTextureSample,x,y)
    if texture.startswith('/MetaHumanCharacter/'):
        local='/Game/Real/'+texture.split('/')[-1]
        if not u.EditorAssetLibrary.does_asset_exist(local):
            orig=u.load_asset(texture)
            if not orig:raise RuntimeError(texture)
            copy=tools.duplicate_asset(local.split('/')[-1],'/Game/Real',orig)
            if not copy or not u.EditorAssetLibrary.save_asset(local,False):
                raise RuntimeError(f'Cannot copy texture {texture}')
        texture=local
    t.texture=u.load_asset(texture)
    if not t.texture:raise RuntimeError(texture)
    return t
def connect(a,out,b,pin):
    if not lib.connect_material_expressions(a,out,b,pin):raise RuntimeError(str((a,out,b,pin)))
def coord(index,tiling,x,y):
    t=node(u.MaterialExpressionTextureCoordinate,x,y)
    t.set_editor_property('coordinate_index',index)
    t.set_editor_property('u_tiling',tiling)
    t.set_editor_property('v_tiling',tiling)
    return t
def surface(name):
    result=tools.create_asset(name,'/Game/Real',u.Material,u.MaterialFactoryNew())
    if not result:raise RuntimeError(f'Cannot create {name}')
    result.set_editor_property('two_sided',True)
    return result
def exists(name):return u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+name)
for i in range(6):
    # Versioned assets force regeneration without deleting older materials.
    name='M_WardFaceSeamV1_'+str(i)
    if exists(name):continue
    mat=surface(name)
    face=sample('/Game/Real/Scan'+str({1:8,5:9}.get(i,i if i<3 else i+2)),1050,-250)
    base=node(u.MaterialExpressionTextureSampleParameter2D,1050,150)
    base.set_editor_property('parameter_name','WardCollarTexture')
    base.texture=u.load_asset('/Game/Real/Scan'+str(i if i<3 else 0))
    if not base.texture:raise RuntimeError('Missing default collar scan')
    connect(coord(1,1,1370,150),'',base,'UVs')
    vertex=node(u.MaterialExpressionVertexColor,990,480)
    tint=node(u.MaterialExpressionMultiply,650,220)
    connect(base,'RGB',tint,'A')
    connect(vertex,'',tint,'B')
    mix=node(u.MaterialExpressionLinearInterpolate,435,0)
    connect(face,'RGB',mix,'A')
    connect(tint,'',mix,'B')
    connect(vertex,'A',mix,'Alpha')
    output(mix,'',u.MaterialProperty.MP_BASE_COLOR)
    emit=node(u.MaterialExpressionMultiply,235,300)
    emit.set_editor_property('const_b',.17)
    connect(mix,'',emit,'A')
    output(emit,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    n=sample('/MetaHumanCharacter/Lookdev_UHM/Skin/Textures/T_SkinMicroNormal',830,730)
    n.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    connect(coord(2,2.6,1110,720),'',n,'UVs')
    soft=node(u.MaterialExpressionLinearInterpolate,440,740)
    flat=node(u.MaterialExpressionConstant3Vector,840,1030)
    flat.set_editor_property('constant',u.LinearColor(0,0,1,1))
    connect(flat,'',soft,'A')
    connect(n,'RGB',soft,'B')
    # Fade the skin micro-normal out, and match the torso material at the rim.
    inv=node(u.MaterialExpressionOneMinus,870,1050)
    connect(vertex,'A',inv,'Input')
    strength=node(u.MaterialExpressionMultiply,660,1050)
    strength.set_editor_property('const_b',.32)
    connect(inv,'',strength,'A')
    connect(strength,'',soft,'Alpha')
    output(soft,'',u.MaterialProperty.MP_NORMAL)
    for face_value,torso_value,prop,y in [
        (.49,.74,u.MaterialProperty.MP_ROUGHNESS,490),
        (.31,.50,u.MaterialProperty.MP_SPECULAR,620)]:
        transition=node(u.MaterialExpressionLinearInterpolate,240,y)
        transition.set_editor_property('const_a',face_value)
        transition.set_editor_property('const_b',torso_value)
        connect(vertex,'A',transition,'Alpha')
        output(transition,'',prop)
    save()
if not exists('M_Cornea'):
    mat=surface('M_Cornea')
    iris=sample('/MetaHumanCharacter/Lookdev_UHM/Eye/Textures/T_Iris001_01_D',1050,0)
    sclera=sample('/MetaHumanCharacter/Lookdev_UHM/Eye/Textures/T_EyeSclera_D',1050,330)
    connect(coord(1,1,1320,330),'',sclera,'UVs')
    vertex=node(u.MaterialExpressionVertexColor,800,680)
    mix=node(u.MaterialExpressionLinearInterpolate,540,0)
    connect(iris,'RGB',mix,'A')
    connect(sclera,'RGB',mix,'B')
    connect(vertex,'A',mix,'Alpha')
    tint=node(u.MaterialExpressionMultiply,300,0)
    connect(mix,'',tint,'A')
    connect(vertex,'',tint,'B')
    output(tint,'',u.MaterialProperty.MP_BASE_COLOR)
    scalar(.115,u.MaterialProperty.MP_ROUGHNESS,260)
    scalar(.62,u.MaterialProperty.MP_SPECULAR,430)
    save()
