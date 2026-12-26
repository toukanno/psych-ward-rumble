#pragma once
#include <cmath>

// 頭と胴で同じ元画像・同じUVを参照する。正面と背面は左右の端点だけを共有する。
namespace WardSeam
{
constexpr int Half=25, Count=2*Half;
constexpr double Width(int portrait) {return portrait==3?32.:28.;}
constexpr double Scale(int job,int portrait)
{
    const double height=job==0?177.:job==1?165.:181.;
    return portrait==5?164./1213.:(height/1213.)*(portrait==3?.975:portrait==4?1.018:1.);
}
inline bool BackOfTriangle(int a,int b,int c,bool fallback)
{
    // UVの端点 0 と 25 は両側にある。隣の頂点から写真の表裏を決める。
    const int slots[]={a,b,c};
    for(int slot:slots)
        if(slot>=0 && slot<Count && slot!=0 && slot!=Half)return slot>Half;
    return fallback;
}
inline int Column(int slot,bool back)
{
    if(slot<0 || slot>=Count)return -1;
    if(back) return slot==0?Half:(slot>=Half?slot-Half:-1);
    return slot<=Half?slot:-1;
}
struct UV {double U,V;};
struct Strip {int Row,Left,Right;};
// Scan0..2 の衿の上で肌が見える帯。白衣の背面200行目には黒い襟が写っている。
// 肌色の領域内にサンプルを絞り、髪・衣服・背景のピクセルを避ける。
constexpr Strip Neck[3][2]={
    {{196,310,379},{180,886,927}},
    {{196,315,370},{192,886,937}},
    {{196,300,353},{176,906,946}}
};
inline UV Sample(int job,bool back,double side,double extent=1.)
{
    const auto band=Neck[job>=0&&job<3?job:0][back?1:0];
    return {(.5*(band.Left+band.Right)+.5+(back?side:-side)*.5*(band.Right-band.Left)*extent)/1254.,
            (band.Row+.5)/1254.};
}
// 実スキャンでズボンと靴の境界が異なるため制服ごとに行を合わせる。
constexpr int AnkleCenter[]={1170,1164,1164};
inline bool SockRow(int job,int row)
{
    return job>=0 && job<3 && std::abs(row-AnkleCenter[job])<=5;
}
}
