import unreal as u
lib=u.EditorAssetLibrary
for i in range(-1,6):
    if i<0 or lib.does_asset_exist('/Game/Real/WardCast%d_Head'%i):
        if not u.WardMode.bake_expressions(i):
            u.log_warning('Ward missing geometry '+str(i))
