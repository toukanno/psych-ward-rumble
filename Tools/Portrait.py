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
for i in range(6):
    name='M_Fibre'+str(i)
    if not u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+name):
        mat=tools.create_asset(name,'/Game/Real',u.Material,u.MaterialFactoryNew())
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_HAIR)
        lib.set_material_usage(mat,u.MaterialUsage.MATUSAGE_HAIR_STRANDS)
        c=node(u.MaterialExpressionConstant3Vector,350,0)
        v=[.022,.012,.083,.135,.017,.058][i]
        c.set_editor_property('constant',u.LinearColor(v,v*.81,v*.72,1))
        lib.connect_material_property(c,'',u.MaterialProperty.MP_BASE_COLOR)
        scalar(.44,u.MaterialProperty.MP_ROUGHNESS,240)
        save()
    if not u.EditorAssetLibrary.does_asset_exist('/Game/Real/Hair'+str(i)):
        if i==5:
            src=u.load_asset('/Game/Real/Hair1')
            hair=tools.duplicate_asset('Hair5','/Game/Real',src)
            slots=hair.get_editor_property('hair_groups_materials')
            for slot in slots:slot.set_editor_property('material',u.load_asset('/Game/Real/'+name))
            hair.set_editor_property('hair_groups_materials',slots)
            u.EditorAssetLibrary.save_loaded_asset(hair,False)
        else:
            assert u.WardMode.build_ward_groom(i,u.load_asset('/Game/Real/'+name))
def sample(texture,x,y):
    t=node(u.MaterialExpressionTextureSample,x,y)
    if texture.startswith('/MetaHumanCharacter/'):
        local='/Game/Real/'+texture.split('/')[-1]
        if not u.EditorAssetLibrary.does_asset_exist(local):
            orig=u.load_asset(texture)
            if not orig:raise RuntimeError(texture)
            tools.duplicate_asset(local.split('/')[-1],'/Game/Real',orig)
            u.EditorAssetLibrary.save_asset(local,False)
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
    result.set_editor_property('two_sided',True)
    return result
def exists(name):return u.EditorAssetLibrary.does_asset_exist('/Game/Real/'+name)
for i in range(6):
    name=('M_Portrait' if i in (1,5) else 'M_Dermis')+str(i)
    if exists(name):continue
    mat=surface(name)
    face=sample('/Game/Real/Scan'+str({1:8,5:9}.get(i,i if i<3 else i+2)),1050,-250)
    base=sample('/Game/Real/Scan'+str(i if i<3 else 0),1050,150)
    connect(coord(1,1,1370,150),'',base,'UVs')
    vertex=node(u.MaterialExpressionVertexColor,990,480)
    tint=node(u.MaterialExpressionMultiply,650,220)
    connect(base,'RGB',tint,'A')
    connect(vertex,'',tint,'B')
    mix=node(u.MaterialExpressionLinearInterpolate,435,0)
    connect(face,'RGB',mix,'A')
    connect(tint,'',mix,'B')
    connect(vertex,'A',mix,'Alpha')
    lib.connect_material_property(mix,'',u.MaterialProperty.MP_BASE_COLOR)
    emit=node(u.MaterialExpressionMultiply,235,300)
    emit.set_editor_property('const_b',.17)
    connect(mix,'',emit,'A')
    lib.connect_material_property(emit,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    n=sample('/MetaHumanCharacter/Lookdev_UHM/Skin/Textures/T_SkinMicroNormal',830,730)
    n.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    connect(coord(2,2.6,1110,720),'',n,'UVs')
    soft=node(u.MaterialExpressionLinearInterpolate,440,740)
    flat=node(u.MaterialExpressionConstant3Vector,840,1030)
    flat.set_editor_property('constant',u.LinearColor(0,0,1,1))
    connect(flat,'',soft,'A')
    connect(n,'RGB',soft,'B')
    soft.set_editor_property('const_alpha',.32)
    lib.connect_material_property(soft,'',u.MaterialProperty.MP_NORMAL)
    scalar(.49,u.MaterialProperty.MP_ROUGHNESS,490)
    scalar(.31,u.MaterialProperty.MP_SPECULAR,620)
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
    lib.connect_material_property(tint,'',u.MaterialProperty.MP_BASE_COLOR)
    scalar(.115,u.MaterialProperty.MP_ROUGHNESS,260)
    scalar(.62,u.MaterialProperty.MP_SPECULAR,430)
    save()
