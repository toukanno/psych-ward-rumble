#pragma once
#include <cmath>

// 新しい原画は上段・下段にそれぞれ同一人物の正面と右側面を収める。
// 表情用の頂点番号、眼球の中心、首50点の座標は変更しない。
namespace WardPortrait
{
inline bool Valid(int id){return id>=0 && id<6;}
inline double Limit(double x,double lo,double hi){return x<lo?lo:x>hi?hi:x;}
inline double Ease(double a,double b,double x)
{
    double t=Limit((x-a)/(b-a),0.,1.);
    return t*t*(3.-2.*t);
}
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
struct UVs{double FrontU,FrontV,SideU,SideV,Side;};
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
    const double neck=Ease(161.,188.,y);
    // 下顎の側面ほど下側の写真を少し早く参照して、顎の縁が水平に切れるのを防ぐ。
    const double underJaw=Ease(139.,159.,y)*(1.-neck)*side*side;
    return {(frontU+.5)/1254.,(frontV+neck*32.+underJaw*20.+.5)/1254.,
            (sideU+.5)/1254.,(sideV+(low+495.-sideV)*neck+.5)/1254.,
            weight};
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
inline RearUV Rear(int id, double lateral, double z, const int (&rows)[130][5])
{
    const bool square=id==0 || id==2;
    const double row=RearRow(id,RigRow(z));
    const int index=int(row);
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
        const double u=center+Limit(lateral/7.6,-.965,.965)*radius;
        return RearUV{u/(square?1254.:1774.),(strip[0]+.5)/(square?1254.:887.)};
    };
    const auto a=sample(index),b=sample(index+1);
    return {a.U+(b.U-a.U)*(row-index),a.V+(b.V-a.V)*(row-index)};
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
