#pragma once
#include <cmath>

// 頭と胴で同じ元画像・同じUVを参照する。正面と背面は左右の端点だけを共有する。
namespace WardSeam
{
constexpr int Half=25, Count=2*Half;
// Scan0/1/2 の首中央（180行）は半幅36/33.5/40。写真の陰影と輪郭の余白を除き、
// 役を変えても同じ人物の喉と肩が同じ幅でつながるようにする。
constexpr double HalfWidths[]={32.,30.,35.,36.,32.,30.};
constexpr double Width(int portrait) {return HalfWidths[portrait>=0 && portrait<6 ? portrait : 0];}

// 200行の首は垂直。225行の肩では、続く実測断面（230行）へ向かう勾配に合わせる。
// 首の幅を各行の写真へ個別に混ぜると、210～215行だけ急に広がる。
constexpr double CollarWidth(int job,double start,double row)
{
    constexpr double target[]={92.,95.5,84.5}, next[]={102.,107.5,95.};
    const int index=job>=0 && job<3 ? job : 0;
    const double t=row<=200.?0.:row>=225.?1.:(row-200.)/25.;
    return start+(target[index]-start)*t*t*(3.-2.*t)+
           (next[index]-target[index])*5.*t*t*(t-1.);
}
constexpr double Scale(int job,int portrait)
{
    const double height=job==0?177.:job==1?165.:181.;
    return portrait==5?164./1213.:(height/1213.)*(portrait==3?.975:portrait==4?1.018:1.);
}
// 頭の下端には、胴と対応する50本の境界辺が1回ずつ現れる必要がある。
// 辺の方向はモデルの巻き順に依存する。端点以外を結ぶ内部辺は数えない。
struct Boundary
{
    int Uses[Count]={};
    void Edge(int a,int b)
    {
        if(a<0 || b<0 || a>=Count || b>=Count)return;
        if((a+1)%Count==b)++Uses[a];
        else if((b+1)%Count==a)++Uses[b];
    }
    void Triangle(int a,int b,int c)
    {
        Edge(a,b); Edge(b,c); Edge(c,a);
    }
    bool Complete() const
    {
        for(int n:Uses)if(n!=1)return false;
        return true;
    }
};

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
    // 前の左端と後ろの右端が同じ位置になる。両端の各色差は8bit原画で2以内。
    {{197,311,379},{181,876,937}},
    {{197,318,367},{192,879,944}},
    {{194,297,355},{176,906,947}}
};
inline UV Sample(int job,bool back,double side)
{
    const auto band=Neck[job>=0&&job<3?job:0][back?1:0];
    return {(.5*(band.Left+band.Right)+.5+(back?side:-side)*.5*(band.Right-band.Left))/1254.,
            (band.Row+.5)/1254.};
}
// 両方に誤った同一のUVが入った場合も検出する。座標は原画の画素単位で比較する。
inline double UVError(UV face,UV body,UV reference)
{
    const auto distance=[](UV a,UV b){return std::hypot(a.U-b.U,a.V-b.V)*1254.;};
    const double between=distance(face,body),f=distance(face,reference),b=distance(body,reference);
    if(!std::isfinite(between) || !std::isfinite(f) || !std::isfinite(b))return 1.e9;
    return between>f && between>b ? between : (f>b ? f : b);
}
template<class Color> inline bool MatchesTint(const Color &actual,const Color &reference)
{
    // 線形色から8ビットへの丸め差のみを許可。境界は完全に不透明。
    return actual.A==255 && std::abs(int(actual.R)-int(reference.R))<=1 &&
           std::abs(int(actual.G)-int(reference.G))<=1 && std::abs(int(actual.B)-int(reference.B))<=1;
}
// 実スキャンでズボンと靴の境界が異なるため制服ごとに行を合わせる。
constexpr int AnkleCenter[]={1170,1164,1164};
inline bool SockRow(int job,int row)
{
    return job>=0 && job<3 && std::abs(row-AnkleCenter[job])<=5;
}
}
