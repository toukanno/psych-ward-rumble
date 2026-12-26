import unreal as u,os
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.MaterialEditingLibrary
def node(cls,x,y):return lib.create_material_expression(mat,cls,-x,y)
def scalar(v,prop,y):
    val=node(u.MaterialExpressionConstant,240,y)
    val.set_editor_property('r',v)
    lib.connect_material_property(val,'',prop)
def save():
    lib.recompile_material(mat)
    u.EditorAssetLibrary.save_loaded_asset(mat)
# 既存の5.8素材はそのまま残し、欠けている新版だけを追加する。
for i in range(6):
    name=f'M_Fibre{i}_V2'
    if not u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+name):
        mat=tools.create_asset(name,'/Game/Real',u.Material,u.MaterialFactoryNew())
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_HAIR)
        lib.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_HAIR_STRANDS)
        c=node(u.MaterialExpressionConstant3Vector,350,0)
        v=[.022,.012,.083,.135,.017,.058][i]
        c.set_editor_property('constant',u.LinearColor(v,v*.81,v*.72,1))
        lib.connect_material_property(c,'',u.MaterialProperty.MP_BASE_COLOR)
        scalar([.47,.49,.52,.54,.44,.46][i],u.MaterialProperty.MP_ROUGHNESS,240)
        save()
    groom='MisakiBob_V2' if i==5 else f'Hair{i}_V2'
    if not u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+groom):
        if not u.WardMode.build_ward_groom(i,u.load_asset('/Game/Real/'+name)):
            raise RuntimeError(f"Cannot build {groom}")
# 七三分けは悠と同じ髪色を使い、既存の6種類は上書きしない。
if not u.EditorAssetLibrary.does_asset_exist('/Game/Real/Hair6_V2'):
    if not u.WardMode.build_ward_groom(6,u.load_asset('/Game/Real/M_Fibre0_V2')):
        raise RuntimeError("Cannot build side part for the first portrait")
# 顔の素材ファイルが残っていても、その参照先だけ欠けた場合には再生成する。
def portrait_texture(source):
    name=source.rsplit('/',1)[-1]
    local='/Game/Real/'+name
    if not u.EditorAssetLibrary.does_asset_exist(local):
        orig=u.load_asset(source)
        if not orig:raise RuntimeError(source)
        if not tools.duplicate_asset(name,'/Game/Real',orig) or not u.EditorAssetLibrary.save_asset(local,False):
            raise RuntimeError('Cannot save '+local)
    return local
skin_normal=portrait_texture('/MetaHumanCharacter/Lookdev_UHM/Skin/Textures/T_SkinMicroNormal')
iris_color=portrait_texture('/MetaHumanCharacter/Lookdev_UHM/Eye/Textures/T_Iris001_01_D')
sclera_color=portrait_texture('/MetaHumanCharacter/Lookdev_UHM/Eye/Textures/T_EyeSclera_D')
def sample(texture,x,y):
    t=node(u.MaterialExpressionTextureSample,x,y)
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
    result.set_editor_property('two_sided',True)
    return result
def exists(name):return u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+name)
for i in range(6):
    # Versioned assets force regeneration without deleting older materials.
    name='M_WardFaceSeamV3_'+str(i)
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
    # UV3のXは歯、Yは頬・耳。襟に白衣や制服が写っていても耳の色に混ざらない。
    details=coord(3,1.,1070,-580)
    cheek=node(u.MaterialExpressionComponentMask,830,-390)
    for channel in "rgba":
        cheek.set_editor_property(channel,channel=="g")
    connect(details,'',cheek,'')
    complexion=node(u.MaterialExpressionLinearInterpolate,400,-120)
    connect(mix,'',complexion,'A')
    connect(vertex,'',complexion,'B')
    connect(cheek,'',complexion,'Alpha')
    mask=node(u.MaterialExpressionComponentMask,830,-580)
    for channel in "rgba":
        mask.set_editor_property(channel,channel=="r")
    connect(details,'',mask,'')
    ivory=node(u.MaterialExpressionConstant3Vector,740,-800)
    ivory.set_editor_property("constant",u.LinearColor(.62,.56,.47,1.))
    enamel=node(u.MaterialExpressionLinearInterpolate,230,-280)
    connect(complexion,'',enamel,'A')
    connect(ivory,'',enamel,'B')
    connect(mask,'',enamel,'Alpha')
    if not lib.connect_material_property(enamel,'',u.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError("Cannot connect facial base color")
    emit=node(u.MaterialExpressionMultiply,235,300)
    emit.set_editor_property('const_b',.17)
    connect(enamel,'',emit,'A')
    lib.connect_material_property(emit,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    n=sample(skin_normal,830,730)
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
    strength.set_editor_property('const_b',[.27,.26,.32,.31,.28,.25][i])
    connect(inv,'',strength,'A')
    connect(strength,'',soft,'Alpha')
    lib.connect_material_property(soft,'',u.MaterialProperty.MP_NORMAL)
    for face_value,torso_value,prop,y in [
        (.49,.74,u.MaterialProperty.MP_ROUGHNESS,490),
        (.31,.50,u.MaterialProperty.MP_SPECULAR,620)]:
        transition=node(u.MaterialExpressionLinearInterpolate,240,y)
        transition.set_editor_property('const_a',face_value)
        transition.set_editor_property('const_b',torso_value)
        connect(vertex,'A',transition,'Alpha')
        lib.connect_material_property(transition,'',prop)
    save()
if not exists('M_Cornea_V2'):
    mat=surface('M_Cornea_V2')
    iris=sample(iris_color,1050,0)
    sclera=sample(sclera_color,1050,330)
    connect(coord(1,1,1320,330),'',sclera,'UVs')
    vertex=node(u.MaterialExpressionVertexColor,800,680)
    mix=node(u.MaterialExpressionLinearInterpolate,540,0)
    connect(iris,'RGB',mix,'A')
    connect(sclera,'RGB',mix,'B')
    connect(vertex,'A',mix,'Alpha')
    tint=node(u.MaterialExpressionMultiply,300,0)
    connect(mix,'',tint,'A')
    connect(vertex,'',tint,'B')
    lib.connect_material_property(tint,'',u.MaterialProperty.MP_BASE_COLOR)
    # 虹彩の艶を残し、白目の強い点反射を抑える。
    finish=node(u.MaterialExpressionLinearInterpolate,230,260)
    finish.set_editor_property('const_a',.115)
    finish.set_editor_property('const_b',.26)
    connect(vertex,'A',finish,'Alpha')
    lib.connect_material_property(finish,'',u.MaterialProperty.MP_ROUGHNESS)
    scalar(.62,u.MaterialProperty.MP_SPECULAR,430)
    save()
