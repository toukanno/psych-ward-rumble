"""UEを起動せず現行ターゲットと元画像の寸法・容量を点検する。"""
import argparse
import json
import re
from pathlib import Path
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
SCANS={0:(1254,1254),1:(1254,1254),2:(1254,1254),3:(2172,724),4:(2172,724),
       5:(1774,887),6:(1774,887),8:(1774,887),9:(1774,887)}


def settings(path):
    # UE の + と ! を含む配列設定を保持する。
    values={}
    section=''
    for line in path.read_text(encoding='utf-8-sig').splitlines():
        if line.startswith('['):
            section=line.strip('[] ')
        elif '=' in line and not line.startswith((';','#')):
            key,value=line.split('=',1)
            values.setdefault(section,{}).setdefault(key.strip(),[]).append(value.strip())
    return values


def rgba_bytes(w,h):
    total=0
    while True:
        total+=4*w*h
        if w==h==1:return total
        w,h=max(1,w//2),max(1,h//2)


def rendering_target(win,mode):
    # 現行の明示設定だけを認定する。別RHIや上書き設定を混ぜた場合は要再評価。
    # エンジンの既定値、端末能力、起動オプション、クック済み資産までは判定しない。
    keys={key:values for key,values in win.items()
          if key.lstrip('+!-.').casefold().endswith(('targetedshaderformats','targetedrhis','defaultgraphicsrhi'))}
    known={'DefaultGraphicsRHI':['DefaultGraphicsRHI_DX11'],
           '!D3D12TargetedShaderFormats':['ClearArray'],
           '+D3D11TargetedShaderFormats':['PCD3D_SM5']}
    shapes=sorted(set(re.findall(r'TEXT\("(/Engine/BasicShapes/[^"]+)"\)',mode)))
    # 生成箇所の数。実行中のインスタンス数や描画コール数とは区別する。
    sites={kind:len(re.findall(r'NewObject\s*<\s*'+kind+r'\s*>',mode))
           for kind in ('UProceduralMeshComponent','UStaticMeshComponent','UInstancedStaticMeshComponent')}
    return dict(configKeys=keys,dx11SM5=keys==known,
                assessment='excluded-by-current-target' if keys==known else 'review-target',
                basicShapeReferences=shapes,
                allocationSites=sites,runtimeCapabilityVerified=False,meshConversionPerformed=False)


def inspect(root=ROOT):
    config=settings(root/'Config/DefaultEngine.ini')
    win=config['/Script/WindowsTargetPlatform.WindowsTargetSettings']
    post=config['/Script/Engine.RendererSettings']
    # 病室や髪の追加処理は .inl 側にもある。ファイルごとに一度ずつ数える。
    paths=sorted(path for path in (root/'Source/Ward').rglob('*') if path.suffix in ('.cpp','.h','.inl') and path.is_file())
    target=rendering_target(win,'\n'.join(path.read_text(encoding='utf8') for path in paths))
    target['scannedSources']=[path.relative_to(root).as_posix() for path in paths]
    scans=[]
    for index,size in SCANS.items():
        path=root/'Art'/f'Scan{index}.png'
        with Image.open(path) as source:
            if source.format!='PNG' or source.size!=size:
                raise ValueError(f'Unexpected texture dimensions or format {path.name}: {source.size}')
            source.load()
        w,h=size
        scans.append(dict(file=path.name,width=w,height=h,sourceBytes=path.stat().st_size,
                          baseRGBA8=w*h*4,fullMipRGBA8=rgba_bytes(w,h)))
    script=(root/'Tools/Surfaces.py').read_text(encoding='utf8')
    return dict(scans=scans,totals={key:sum(row[key] for row in scans)
                for key in ('sourceBytes','baseRGBA8','fullMipRGBA8')},
                dx11SM5=target['dx11SM5'],naniteAssessment=target['assessment'],meshTarget=target,
                importNeverStream="set_editor_property('never_stream',True)" in script,
                exposureDefaultOff=post.get('r.DefaultFeature.AutoExposure')==['False'],
                blurDefaultOff=post.get('r.DefaultFeature.MotionBlur')==['False'],
                cookedTexturesInspected=False,measuredVRAM=None)


if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--output',type=Path,default=ROOT/'Saved/GraphicsOffline/Rendering.json')
    args=p.parse_args()
    data=inspect()
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_text(json.dumps(data,indent=2),encoding='utf8')
    print(json.dumps(data['totals']))
