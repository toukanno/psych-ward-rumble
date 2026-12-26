"""Windows / UE のローカルビルド・撮影・比較を変更ごとに再実行する。"""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import time

from OfflineGraphicsLoop import ROOT, fingerprint, wait_for_edit
from VisualQA import compare_stages, stage_captures


def run_build(previous=None):
    start = fingerprint(ROOT)
    output = ROOT / 'Saved' / 'GraphicsBuilds'
    output.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix='run-', dir=output))
    info = dict(source=start, buildAndCapturesVerified=False, visualReviewRequired=True)
    try:
        # 毎回新しいプロセスで起動し、前回のPythonモジュールや撮影結果を再利用しない。
        receipt = work/'stage.txt'
        release_root=(ROOT/'Saved/Release').resolve()
        existing={p.name for p in release_root.glob('Ward03-Local-*')}
        cmd = [sys.executable, '-B', str(ROOT/'Tools/Release.py'), '--local',
               '--graphics-preview', '--stage-receipt', str(receipt)]
        with (work/'build.log').open('wb') as log:
            subprocess.run(cmd, check=True, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT)
        stage = Path(receipt.read_text(encoding='utf8')).resolve()
        if stage.parent != release_root or not stage.name.startswith('Ward03-Local-') or stage.name in existing:
            raise RuntimeError('Unexpected release location')
        info['stage'] = str(stage)
        if fingerprint(ROOT) != start:
            raise RuntimeError('Sources changed during the build. Results excluded from baseline.')
        if previous is not None:
            info['previous'] = str(previous)
            result = compare_stages(previous, stage)
            info['captureCount'] = result['captureCount']
            info['comparisonCount'] = result['count']
            info['missingFromBaseline'] = result['missingFromBaseline']
            (work/'comparison.json').write_text(json.dumps(result,indent=2),encoding='utf8')
        else:
            # 初回も全撮影群と、同一ビルド内の比較結果を検証してから基準にする。
            groups=stage_captures(stage)
            info['captureCount']=sum(group['count'] for group in groups.values())
        if fingerprint(ROOT) != start:
            raise RuntimeError('Sources changed during image comparison. Results excluded from baseline.')
        info['buildAndCapturesVerified'] = True
        return stage
    except (OSError, ValueError, TypeError, KeyError, RuntimeError, subprocess.SubprocessError) as exc:
        info['failure'] = str(exc)
        return None
    finally:
        (work/'report.json').write_text(json.dumps(info,indent=2,ensure_ascii=False),encoding='utf8')
        print(work/'report.json', info.get('failure','撮影完了。画質の確認待ち'), flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--watch',action='store_true',help='変更のたびに再ビルド・撮影する')
    parser.add_argument('--baseline',type=Path,help='前回の Saved/Release/Ward03-Local-* ディレクトリ')
    args = parser.parse_args()
    previous = args.baseline.resolve() if args.baseline else None
    while True:
        try:
            start = fingerprint(ROOT)
            current = run_build(previous)
            if current is not None:
                previous = current
            if not args.watch:
                return 0 if current is not None else 1
            # 失敗しても基準画像は維持する。同一入力でビルドを無限に繰り返さない。
            wait_for_edit(start)
        except OSError as exc:
            if not args.watch:
                raise
            print(exc,flush=True)
        time.sleep(2)


if __name__=='__main__':
    sys.exit(main())
