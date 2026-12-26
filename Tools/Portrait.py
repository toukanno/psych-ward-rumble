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
    if not u.EditorAssetLibrary.save_loaded_asset(mat,False):raise RuntimeError("Cannot save "+name)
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
def channel(uv,key,x,y):
    mask=node(u.MaterialExpressionComponentMask,x,y)
    for ch in "rgba":
        mask.set_editor_property(ch,ch==key)
    connect(uv,'',mask,'')
    return mask
def exists(name):return u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+name)
for i in range(6):
    # Versioned assets force regeneration without deleting older materials.
    name='M_WardFaceSeamV4_'+str(i)
    if exists(name):continue
    mat=surface(name)
    # WardPortrait.h と同じ並び。前面と側面は同じ原画、後頭部は既存の背面写真。
    atlas='/Game/Real/'+('WardMenV1','WardWomenV1','WardMenV1','WardMenV2','WardMenV2','WardWomenV1')[i]
    scan='/Game/Real/Scan'+str((0,8,2,5,6,9)[i])
    front=sample(atlas,1570,-520)
    rear=sample(scan,1570,-250)
    side=sample(atlas,1210,-770)
    connect(coord(2,1.,1480,-740),'',side,'UVs')
    # UV0の島は必ず1三角形ごとに分離。正面U<.42、背面U>.52。
    offset=node(u.MaterialExpressionSubtract,1770,-1020)
    offset.set_editor_property('const_b',.42)
    connect(channel(coord(0,1.,2200,-1020),'r',1990,-1020),'',offset,'A')
    scale=node(u.MaterialExpressionMultiply,1540,-1020)
    scale.set_editor_property('const_b',10.)
    connect(offset,'',scale,'A')
    back=node(u.MaterialExpressionSaturate,1320,-1020)
    connect(scale,'',back,'')
    axis=node(u.MaterialExpressionLinearInterpolate,1190,-460)
    connect(front,'RGB',axis,'A')
    connect(rear,'RGB',axis,'B')
    connect(back,'',axis,'Alpha')
    # UV3のXは歯のマスク、Yは横顔の混合率。襟はこの合成の後で適用する。
    details=coord(3,1.,1120,-1290)
    profile=node(u.MaterialExpressionLinearInterpolate,830,-370)
    connect(axis,'',profile,'A')
    connect(side,'RGB',profile,'B')
    connect(channel(details,'g',930,-1050),'',profile,'Alpha')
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
    connect(profile,'',mix,'A')
    connect(tint,'',mix,'B')
    connect(vertex,'A',mix,'Alpha')
    mask=channel(details,'r',680,-1040)
    ivory=node(u.MaterialExpressionConstant3Vector,740,-800)
    ivory.set_editor_property("constant",u.LinearColor(.62,.56,.47,1.))
    enamel=node(u.MaterialExpressionLinearInterpolate,230,-280)
    connect(mix,'',enamel,'A')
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
    connect(coord(0,10.,1110,720),'',n,'UVs')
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
