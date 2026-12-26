"""UE Editorから実行。旧版の髪と素材を保持し、新しい名前で生成する。"""
import unreal as u


def generate_hair():
    assets=u.EditorAssetLibrary
    lib=u.MaterialEditingLibrary
    tools=u.AssetToolsHelpers.get_asset_tools()
    # 6人と、人物0用の比較撮影限定の七三分け。既存の髪色を維持する。
    shades=(.022,.012,.083,.135,.017,.058,.022)
    roughness=(.44,.46,.48,.52,.43,.45,.47)
    for index,shade in enumerate(shades):
        name=f'M_WardFibreV2_{index}'
        path='/Game/Real/'+name
        groom=f'/Game/Real/WardGroomV2_{index}'
        if not assets.does_asset_exist(path):
            mat=tools.create_asset(name,'/Game/Real',u.Material,u.MaterialFactoryNew())
            if not mat:raise RuntimeError('Failed to create '+path)
            mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_HAIR)
            use=u.MaterialUsage.MATUSAGE_HAIR_STRANDS
            if hasattr(lib,'set_base_material_usage'):
                lib.set_base_material_usage(mat,use,True)
            else:
                lib.set_material_usage(mat,use)
            rgb=lib.create_material_expression(mat,u.MaterialExpressionConstant3Vector,-350,0)
            rgb.set_editor_property('constant',u.LinearColor(shade,shade*.81,shade*.72,1))
            rough=lib.create_material_expression(mat,u.MaterialExpressionConstant,-240,240)
            rough.set_editor_property('r',roughness[index])
            if not (lib.connect_material_property(rgb,'',u.MaterialProperty.MP_BASE_COLOR)
                    and lib.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)):
                raise RuntimeError('Invalid fibre connections '+path)
            lib.recompile_material(mat)
            if not assets.save_loaded_asset(mat):raise RuntimeError('Failed to save '+path)
        material=u.load_asset(path)
        if not material or lib.get_num_material_expressions(material)<2:
            raise RuntimeError('Invalid fibre material '+path)
        if not assets.does_asset_exist(groom):
            if not u.WardMode.build_ward_groom(index,material):
                raise RuntimeError('Unable to build fitted roots '+groom)
        if not u.load_asset(groom):
            raise RuntimeError('Missing groom '+groom)


generate_hair()
