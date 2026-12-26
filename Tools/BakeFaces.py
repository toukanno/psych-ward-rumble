import unreal as u
from pathlib import Path
lib=u.EditorAssetLibrary
if not lib.does_asset_exist('/Game/Real/MisakiBob_V2'):
    if not u.WardMode.build_ward_groom(5,u.load_asset('/Game/Real/M_Fibre5_V2')):
        raise RuntimeError('Cannot build MisakiBob_V2')
# エディターに認識されない個別DNAも後段のExpressions.pyはファイルで検出する。
# 前回の表情データと混ざらないよう、必要な書き出しが失敗した時点で止める。
for i in range(-1, 6):
    name = 'WardDNA' if i < 0 else f'WardCast{i}_Head'
    if i >= 0 and not lib.does_asset_exist('/Game/Real/' + name):
        if (Path(u.Paths.project_content_dir()) / 'Real' / (name + '.uasset')).is_file():
            raise RuntimeError(f'Cannot load expression source {name}')
        continue
    if not u.WardMode.bake_expressions(i):
        raise RuntimeError(f'Cannot export {name} to Expression{i}.bin')
