"""Optional UE Editor-only skin scattering A/B material, never the gameplay default."""
import unreal as u

lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
for i in range(6):
    src=f"/Game/Real/M_WardFaceSeamV1_{i}"
    dest=f"/Game/Real/M_WardFaceSSSPreviewV1_{i}"
    if assets.does_asset_exist(dest):
        continue
    if not assets.does_asset_exist(src):
        raise RuntimeError(f"Generate base seam material first: {src}")
    mat=assets.duplicate_asset(src,dest)
    if not mat:raise RuntimeError(f"Cannot duplicate {src}")
    try:
        mat.set_editor_property("shading_model",u.MaterialShadingModel.MSM_SUBSURFACE)
        vertex=lib.create_material_expression(mat,u.MaterialExpressionVertexColor,-1250,1450)
        inv=lib.create_material_expression(mat,u.MaterialExpressionOneMinus,-990,1450)
        color=lib.create_material_expression(mat,u.MaterialExpressionConstant3Vector,-990,1650)
        color.set_editor_property("constant",u.LinearColor(.30,.105,.075,1))
        mix=lib.create_material_expression(mat,u.MaterialExpressionMultiply,-730,1450)
        opacity=lib.create_material_expression(mat,u.MaterialExpressionLinearInterpolate,-450,1700)
        opacity.set_editor_property("const_a",.62)
        opacity.set_editor_property("const_b",1.)
        def link(a,output,b,pin):
            if not lib.connect_material_expressions(a,output,b,pin):
                raise RuntimeError(f"Cannot connect {pin}")
        link(vertex,"A",inv,"Input")
        link(inv,"",mix,"A")
        link(color,"",mix,"B")
        link(vertex,"A",opacity,"Alpha")
        if not lib.connect_material_property(mix,"",u.MaterialProperty.MP_SUBSURFACE_COLOR):
            raise RuntimeError("Cannot connect subsurface color")
        if not lib.connect_material_property(opacity,"",u.MaterialProperty.MP_OPACITY):
            raise RuntimeError("Cannot connect opacity")
        lib.recompile_material(mat)
        if not assets.save_loaded_asset(mat):
            raise RuntimeError("Cannot save preview material")
    except Exception:
        # Do not leave a partially generated material that could be mistaken for success.
        # This asset is new in this script invocation; the base is never edited/deleted.
        assets.delete_asset(dest)
        raise
