import unreal as u
lib=u.EditorAssetLibrary
if not lib.does_asset_exist('/Game/Real/MisakiBob_V2'):
    if not u.WardMode.build_ward_groom(5,u.load_asset('/Game/Real/M_Fibre5_V2')):
        raise RuntimeError('Cannot build MisakiBob_V2')
for i in range(-1,6):
    if i<0 or lib.does_asset_exist('/Game/Real/WardCast%d_Head'%i):
        if not u.WardMode.bake_expressions(i):
            u.log_warning('Ward missing geometry '+str(i))
