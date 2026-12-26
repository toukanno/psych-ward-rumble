"""UEの表情出力に失敗したら、前回の中間ファイルを読み出す工程へ進めない。"""
from pathlib import Path
import struct
import unreal as u

lib=u.EditorAssetLibrary
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
for i in range(-1,6):
    if i>=0 and not lib.does_asset_exist('/Game/Real/WardCast%d_Head'%i):
        # Expressions.py はファイルの存在で対象を選ぶ。登録と実体が食い違えば中止する。
        if (root/'Content/Real'/f'WardCast{i}_Head.uasset').is_file():
            raise RuntimeError(f'WardCast{i}_Head exists on disk but could not be loaded')
        continue
    path=root/'Saved'/f'Expression{i}.bin'
    before=path.stat().st_mtime_ns if path.is_file() else None
    # MorphBake.inl の bool は書き込みの成否を返す。既存ファイルの有無で代用しない。
    if not u.WardMode.bake_expressions(i):
        raise RuntimeError(f'Cannot bake Ward expression {i}')
    if not path.is_file() or path.stat().st_mtime_ns==before:
        raise RuntimeError(f'Ward expression output was not refreshed: {path.name}')
    with path.open('rb') as stream:
        # LOD 0/2ごとに頂点数・ターゲット数と少なくとも1頂点を持つ。
        if stream.read(4)!=struct.pack('<i',2) or path.stat().st_size<4+2*(8+12):
            raise RuntimeError(f'Invalid Ward expression layers: {path.name}')
