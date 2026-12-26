"""UEを起動せず現行ターゲットと元画像の寸法・容量を点検する。"""
import argparse
import json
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


def inspect(root=ROOT):
    config=settings(root/'Config/DefaultEngine.ini')
    win=config['/Script/WindowsTargetPlatform.WindowsTargetSettings']
    post=config['/Script/Engine.RendererSettings']
    dx11=(win.get('DefaultGraphicsRHI')==['DefaultGraphicsRHI_DX11'] and
          win.get('+D3D11TargetedShaderFormats')==['PCD3D_SM5'] and
          win.get('!D3D12TargetedShaderFormats')==['ClearArray'] and not win.get('+D3D12TargetedShaderFormats'))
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
                dx11SM5=dx11,naniteAssessment='excluded-by-current-target' if dx11 else 'review-target',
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
