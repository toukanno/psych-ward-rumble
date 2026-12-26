#pragma once
#include <cmath>

// 新しい原画は上段・下段にそれぞれ同一人物の正面と右側面を収める。
// 表情用の頂点番号、眼球の中心、首50点の座標は変更しない。
namespace WardPortrait
{
inline bool Valid(int id){return id>=0 && id<6;}
inline bool Female(int id){return id==1 || id==5;}
inline double Limit(double x,double lo,double hi){return x<lo?lo:x>hi?hi:x;}
inline double Ease(double a,double b,double x)
{
    double t=Limit((x-a)/(b-a),0.,1.);
    return t*t*(3.-2.*t);
}
inline double Gauss(double x){return std::exp(-x*x);}
struct Marks
{
    double Center,Top,Eye,Nose,Lip,Chin;
    double EarX,SideTop,SideEye,SideNose,SideLip,SideChin;
};
constexpr Marks MarksById[]={
    {336,48,266,348,400,481, 914,50,262,332,394,458},
    {331,41,265,350,403,480, 907,38,262,338,392,455},
    {333,676,881,960,1016,1099, 894,681,887,951,1021,1082},
    {330,75,236,315,373,460, 897,75,242,307,379,449},
    {337,678,881,961,1012,1090, 907,679,888,956,1022,1080},
    {340,672,897,976,1031,1112, 909,676,894,966,1022,1089}
};
struct UVs{double FrontU,FrontV,SideU,SideV,Side,Head;};
inline double Map(double y,double top,double eye,double nose,double lip,double chin)
{
    if(y<96.)return top+(eye-top)*Limit((y-18.)/78.,0.,1.);
    if(y<123.)return eye+(nose-eye)*(y-96.)/27.;
    if(y<140.)return nose+(lip-nose)*(y-123.)/17.;
    return lip+(chin-lip)*Limit((y-140.)/21.,0.,1.);
}
// 同じ高さの肌同士を混ぜる。横顔写真の顎と首の間の背景を横断しない。
inline UVs Project(int id,double y,double side,double forward,double x)
{
    const auto &m=MarksById[Valid(id)?id:0];
    const double low=m.Eye>627.?627.:0.;
    const double frontV=Map(y,m.Top,m.Eye,m.Nose,m.Lip,m.Chin);
    const double sideV=Map(y,m.SideTop,m.SideEye,m.SideNose,m.SideLip,m.SideChin);
    const double jaw=Ease(107.,154.,y),tip=Ease(136.,161.,y);
    const double crown=Ease(18.,74.,y);
    const double span=(58.+94.*crown)*(1.-jaw*.22-tip*.22);
    const double edge=.86-(id==1?.092*Ease(108.,121.,y):0.);
    const double frontU=m.Center-span*Limit(side,-edge,edge);
    const double rear=850.-88.*Ease(18.,74.,y)+80.*Ease(115.,157.,y);
    const double right=990.+67.*Ease(20.,72.,y);
    double sideU=Limit(m.EarX+2.88*(x+4.),rear,right);
    const double under=Ease(150.,166.,y);
    sideU+=(Limit(sideU,850.,974.)-sideU)*under;
    const double weight=1.-Ease(.35,.74,std::abs(forward));
    const double neck=Ease(161.,Female(id)?198.:188.,y);
    // 下顎の側面ほど下側の写真を少し早く参照して、顎の縁が水平に切れるのを防ぐ。
    const double underJaw=Ease(139.,159.,y)*(1.-neck)*side*side;
    const double chinLift=Female(id)?Ease(154.,171.,y)*(1.-neck)*14.:0.;
    return {(frontU+.5)/1254.,(frontV+neck*32.+(Female(id)?10.*Ease(184.,225.,y):0.)+chinLift+underJaw*(Female(id)?9.:20.)+.5)/1254.,
            (sideU+.5)/1254.,(sideV+(low+495.-sideV)*neck+.5)/1254.,
            weight,1.-Ease(166.,186.,y)};
}
struct Profile{double Row,Front,Back,Width;};
// 一体型モデルの縦断面。顔の深さは額、鼻根、上唇、下唇、顎の順に変える。
constexpr Profile Shape[]={
  {18,9,10,8},{20,22,24,18},{24,37,37,27},{34,48,52,39},{48,57,66,48},
  {65,61,74,53},{81,62,75,54},{88,62,74,54},{96,59,73,54},
  {105,59,71,53},{116,59,68,51},{123,59,64,49},{130,59,60,47},
  {136,60,56,45},{140,59.5,54,44},{143,60,52,43},{147,57,50,42},
  {154,57,47,39},{158,54,45,36},{161,48,44,34},{166,37,42,33},
  {173,33,40,33},{183,33,40,34}
};
inline Profile Ring(double y)
{
    for(unsigned i=1;i<sizeof(Shape)/sizeof(Shape[0]);++i)
    {
        auto a=Shape[i-1],b=Shape[i];
        if(y>b.Row)continue;
        const double t=Limit((y-a.Row)/(b.Row-a.Row),0.,1.);
        // 断面間では傾きを共有し、鼻先や顎先が折れ線にならないようにする。
        const auto &before=Shape[i>1?i-2:0];
        const auto &after=Shape[i+1<sizeof(Shape)/sizeof(Shape[0])?i+1:i];
        auto smooth=[&](double Profile::*field)
        {
            const double m0=(b.*field-before.*field)/(b.Row-before.Row);
            const double m1=(after.*field-a.*field)/(after.Row-a.Row);
            return a.*field+(b.*field-a.*field)*t*t*(3.-2.*t)+
                (b.Row-a.Row)*t*(1.-t)*((1.-t)*m0-t*m1);
        };
        return {y,smooth(&Profile::Front),smooth(&Profile::Back),smooth(&Profile::Width)};
    }
    return {y,33,40,34};
}
inline void Fit(int id,int job,double y,double c,double s,double &x,double &lateral)
{
    if(y>=200.)return;
    const auto ring=Ring(y);
    const bool woman=Female(id);
    double width=ring.Width*(woman?.965:id==3?1.125:1.03);
    const double hair=Ease(18.,42.,y)*(1.-Ease(76.,132.,y));
    width+=hair*(id==5?9.:id==4?8.:id==0?5.:0.);
    const double e=Gauss((y-111.)/15.)*Gauss((c-.015)/.165);
    const double jaw=Ease(110.,143.,y)*(1.-Ease(156.,173.,y));
    const double zygoma=Gauss((y-111.)/12.)*Gauss((std::abs(s)-.56)/.22);
    double p=c*(c<0.?ring.Back:ring.Front);
    if(c>0.)
    {
        // 鼻筋は中央部に限定。頬骨と眼窩は両側の同じ位置に置く。
        const double nose=Gauss(s/.164)*((woman?7.1:8.4)*Gauss((y-117.)/14.)+4.6*Gauss((y-(woman?121.:122.))/(woman?7.3:6.2)));
        const double orbit=Gauss((std::abs(s)-.39)/.19)*Gauss((y-96.)/6.);
        const double lips=Gauss(s/.265)*(2.*Gauss((y-137.)/2.8)+1.85*Gauss((y-143.)/2.7));
        p+=Ease(0.,.36,c)*(nose+2.8*zygoma-2.6*orbit+lips)+9.*s*s*c;
    }
    if (woman && c>0.)
    {
        // 顎下に短い平面をとり、顎の輪郭が首にそのまま流れ込むのを防ぐ。
        p-=c*(4.5*Gauss((y-168.)/9.)+1.5*Gauss((y-142.)/6.)+1.4*Gauss((y-97.)/7.));
    }
    if(id==1 && c<0.)p-=19.*Gauss((y-116.)/18.)*Gauss(s/.44)*Ease(0.,.55,-c);
    // 顎先を二度通らず、喉から襟へ直接つなぐ。194行以降は元の胴と一致。
    const double throat=job==0 ? 36. : job==1 ? 33.5 : 40.;
    const double base=.5*((2.*throat+3.)*c-5.);
    p+=(base-p)*Ease(166.,191.,y);
    x+=(p-x)*(1.-Ease(191.,196.,y));
    const double neckWidth=woman ? 28.5 : id==3 ? 39. : 35.;
    const double outline=width+(woman?3.5:4.)*e-(woman?4.:0.)*jaw;
    double w=outline+(neckWidth-outline)*Ease(152.,168.,y);
    lateral+=(s*w-lateral)*(1.-Ease(170.,194.,y));
}

// リグ側ではバインド時の顔座標を使用する。目と唇を基準に原画の行を合わせる。
inline double RigRow(double z)
{
    if(z>=160.745)return 96.-78.*Limit((z-160.745)/(171.8-160.745),0.,1.);
    if(z>=156.2)return 96.+27.*(160.745-z)/(160.745-156.2);
    if(z>=153.5)return 123.+17.*(156.2-z)/2.7;
    if(z>=150.)return 140.+21.*(153.5-z)/3.5;
    return 161.+22.*Limit((150.-z)/3.,0.,1.);
}
inline UVs Rig(int id,double lateral,double depth,double z)
{
    const double row=RigRow(z);
    // 眼球の左右中心 ±3.185cm を各原画の瞳の間隔に合わせる。
    constexpr double eyeHalf[]={57.5,58.5,57.,60.5,54.,60.};
    const double eyeWidth=152.*3.185/eyeHalf[Valid(id)?id:0];
    const double side=lateral/(eyeWidth*(1.-.30*Ease(112.,158.,row)));
    const double forward=Limit((depth-2.)/8.,-1.,1.);
    return Project(id,row,side,forward,(depth-2.7)/.145);
}
inline double RearRow(int id,double y)
{
    constexpr double end[]={112.,124.,104.,110.,119.,122.};
    return Limit((y-18.)*.702+5.,4.,end[Valid(id)?id:0]);
}

struct RearUV { double U,V; };
// 後頭部は既存の背面写真を使用する。首の方で髪の幅が急変しないよう隣の行と補間する。
inline RearUV RearSample(int id, double side, double row, const int (&rows)[130][5])
{
    const bool square=id==0 || id==2;
    row=Limit(row,3.,129.);
    const int index=row>=129.?128:int(row);
    auto sample=[&](int i)
    {
        const auto &strip=rows[i];
        double center=.5*(strip[3]+strip[4]), radius=.5*(strip[4]-strip[3]);
        if(id==1)
        {
            const double fade=Ease(38.,63.,i);
            center+=(1320.-center)*fade;
            radius+=(164.-38.*Ease(63.,97.,i)-radius)*fade;
        }
        const double u=center+Limit(side,-.965,.965)*radius;
        return RearUV{u/(square?1254.:1774.),(strip[0]+.5)/(square?1254.:887.)};
    };
    const auto a=sample(index),b=sample(index+1);
    return {a.U+(b.U-a.U)*(row-index),a.V+(b.V-a.V)*(row-index)};
}
inline RearUV Rear(int id, double lateral, double z, const int (&rows)[130][5])
{
    return RearSample(id,lateral/7.6,RearRow(id,RigRow(z)),rows);
}
// 頭と胴が共有する端点0・25では隣の頂点を見て、同じ側の襟を選ぶ。
inline bool BackOfTriangle(int a,int b,int c,bool fallback)
{
    const int slots[]={a,b,c};
    for(int slot:slots)
        if(slot>=0 && slot<50 && slot!=0 && slot!=25)return slot>25;
    return fallback;
}
}
