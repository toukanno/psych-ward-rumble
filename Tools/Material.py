import unreal as u
lib = u.MaterialEditingLibrary
m = u.AssetToolsHelpers.get_asset_tools().create_asset("M_Ward", "/Game", u.Material, u.MaterialFactoryNew())
if m:
    def node(kind,name,value,prop,y):
        p = lib.create_material_expression(m,kind,-480,y)
        p.set_editor_property("parameter_name",name)
        p.set_editor_property("default_value",value)
        lib.connect_material_property(p,"",prop)
    node(u.MaterialExpressionVectorParameter,"Paint",u.LinearColor(1,1,1,1),u.MaterialProperty.MP_BASE_COLOR,-420)
    node(u.MaterialExpressionVectorParameter,"Glow",u.LinearColor(0,0,0,1),u.MaterialProperty.MP_EMISSIVE_COLOR,-180)
    node(u.MaterialExpressionScalarParameter,"Finish",0.4,u.MaterialProperty.MP_ROUGHNESS,100)
    node(u.MaterialExpressionScalarParameter,"Steel",0.0,u.MaterialProperty.MP_METALLIC,280)
    lib.recompile_material(m)
    u.EditorAssetLibrary.save_loaded_asset(m)
