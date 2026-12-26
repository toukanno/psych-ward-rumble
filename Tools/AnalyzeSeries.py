from pathlib import Path
import csv,statistics
root=Path(__file__).resolve().parents[1]
src=root/'Saved/Series.csv'
with src.open(encoding='utf-8-sig') as f:rows=[{k:float(v) for k,v in r.items()} for r in csv.DictReader(f)]
assert len(rows)==90 and len({(r['Run'],r['Variant']) for r in rows})==90
assert all(max(r['Medical'],r['Patient'])==7 or r['Seconds']>=89.9 for r in rows)
def pct(a,b):return f'{100*a/b:.1f}%' if b else '—'
lines=['# 90試合の自動対戦結果','','30通りの乱数で、各役10試合ずつを3条件で比較。進行は1秒30ステップ。描画を省き、当たり判定・AI・得点はゲーム本体で計算した。通常の操作役はCPUによる自動操作で、人間の勝率とは異なる。','','|条件|患者勝利|医療勝利|平均秒数|医療先取率|先取後の逆転負け率|復帰3秒以内の再KO数|平均ノック数|操作役勝率|','|---|---:|---:|---:|---:|---:|---:|---:|---:|']
for v,name in enumerate(['通常','密会なし','操作役無操作']):
    data=[r for r in rows if r['Variant']==v]
    assert len(data)==30
    def total(k):return sum(r[k] for r in data)
    def wins(r):return int(r['Medical']>r['Patient']) if r['Medical']!=r['Patient'] else -1
    ns=sum(r['FirstPoint']>=0 for r in data)
    result=[name,sum(wins(r)==0 for r in data),sum(wins(r)==1 for r in data),round(total('Seconds')/30,2),pct(sum(r['FirstPoint']==1 for r in data),ns),pct(sum(wins(r)>=0 and wins(r)!=r['FirstPoint'] for r in data),ns),int(total('QuickKO')),round(total('Knocks')/30,2),pct(sum(wins(r)==int(r['Job']!=0) for r in data),30)]
    lines.append('|'+'|'.join(map(str,result))+'|')
    print(result)
    if v==0:
        summary=['','## 通常試合','',f'操作役の平均有効ダメージ {total("PlayerDamage")/30:.1f}、他CPU1人あたり {total("CpuDamage")/150:.1f}。平均発射数 {total("Shots")/30:.1f}。']
        for name,key in zip(['回転枕','カート','ハンコ'],['Patient','Cart','Stamp']):
            used=total(key+'Uses');hit=total(key+'Hits')
            summary.append(f'- {name}は{used:.0f}回発動。1人以上に命中した割合は{pct(hit,used)}。')
        for job,name in enumerate(['患者','看護師','医師']):
            sub=[r for r in data if r['Job']==job]
            summary.append(f'- {name}操作での平均決着時間は{statistics.mean(r["Seconds"] for r in sub):.1f}秒。操作側勝率は{pct(sum(wins(r)==int(job!=0) for r in sub),len(sub))}。')
for name,job in [('患者',0),('看護師',1),('医師',2)]:
    sub=[r for r in rows if r['Variant']==0 and r['Job']==job]
    uses=sum(r['StampUses'] for r in sub)
    summary.append(f'- {name}操作時のハンコ発動は10試合で{uses:.0f}回、試合時間1分あたり{60*uses/sum(r["Seconds"] for r in sub):.1f}回。')
lines+=summary
(root/'Dist/Series.md').write_text('\n'.join(lines)+'\n',encoding='utf8')
(root/'Dist/Series.csv').write_bytes(src.read_bytes())
