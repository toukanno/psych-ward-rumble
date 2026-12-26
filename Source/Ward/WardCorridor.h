#pragma once
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace WardCorridor
{
// cm 単位。通路の着色範囲を示す値で、移動や当たり判定には使わない。
constexpr double BayPitch=530., HallEdge=730., Opening=213., DoorHeight=238.;
constexpr double Inner=407., Outer=627., Stripe=4.;
constexpr double ExamX=-1080., ExamY=-487., LeafWidth=96., Travel=99.;
constexpr int Teal=0x426e70, Pale=0xd2dcda, Metal=0x95adc4, Rubber=0x162237, White=0xe3f2f6;
enum class Group { Floor, Header, Trolley };

// 西棟の診察室だけが対象。センサーは対戦エリア西端の手前で反応する。
// 近づく時と離れる時で閾値を変え、境界を往復しても扉をばたつかせない。
struct AutoDoor
{
    double Phase=1.;
    bool OpeningNow=true;
    double Offset()const{return LeafWidth*.5+Travel*Phase*Phase*(3.-2.*Phase);}
    bool Step(double x,double y,double dt,bool reduced)
    {
        const double previous=Phase;
        if(reduced)
        {
            OpeningNow=true;
            Phase=1.;
        }
        else if(std::isfinite(dt) && dt>0.)
        {
            const double dx=x+710.,dy=y-ExamY;
            const double limit=OpeningNow?365.:265.;
            OpeningNow=dx*dx+dy*dy<limit*limit;
            Phase=std::clamp(Phase+std::min(dt,.05)*(OpeningNow?1.6:-1.05),0.,1.);
        }
        return Phase!=previous;
    }
};

struct Piece
{
    double X,Y,Z,Depth,Width,Height;
    int Color,Shape;
    double Roll;
    int Batch()const{return Color | (Shape<<24);}
};

template<class Emit>
inline void Build(Group group, Emit emit)
{
    auto put=[&](double x,double y,double z,double d,double w,double h,int color,int shape=0,double roll=0.) {
        emit(Piece{x,y,z,d,w,h,color,shape,roll});
    };
    if(group==Group::Floor)
    {
        // 左右の通路を幅216cmの縁取りで示す。病室側では入口の分だけ線を切る。
        for(int side:{-1,1})
        {
            put(-100,side*Inner,.15,1780,Stripe,.3,Teal);
            for(int bay=-1;bay<=1;++bay)
            {
                const double center=bay*BayPitch;
                for(int s:{-1,1})
                {
                    const double segment=(BayPitch-Opening)*.5;
                    put(center+s*(Opening+segment)*.5,side*Outer,.15,segment,Stripe,.3,Teal);
                    put(center+s*Opening*.5,side*(Outer+12),.15,Stripe,20,.3,Teal);
                }
            }
            // 等間隔の目印を内側の線に添え、遠近感を出す。
            for(int i=-4;i<=3;++i) put(i*BayPitch*.5,side*(Inner+8),.15,46,4,.3,Pale);
        }
        return;
    }
    if(group==Group::Header)
    {
        // 通路の先を隠さない高さに梁と足元の線に平行な見切りを置く。
        for(int side:{-1,1})
        {
            for(int axis=-3;axis<=3;axis+=2)
            {
                const double x=axis*BayPitch*.5, y=side*(Outer+Inner)*.5;
                put(x,y,343,17,340,38,0xd6d7ce);
                put(x,y,323,19,341,2,Teal);
            }
        }
        return;
    }
    // 看護師ワゴンの全パーツを同一の可動ルートに取り付ける。
    for(int s:{-1,1})
    {
        put(62,s*31.,58,52,3,89,Metal);
        put(62,s*27.,104,52,3,6,Metal);
        put(38,s*29.,104,8,3,9,Metal);
        for(int t:{-1,1})
        {
            const double x=62+t*21.,y=s*28.;
            put(x,y,8,16,16,7,Rubber,2,90);
            put(x,y,8,9,9,9,Metal,2,90);
            put(x,y,17,6,6,8,Metal);
        }
    }
    for(int n=0;n<4;++n)
    {
        const double z=29.+n*19;
        put(62,0,z,48,59,18,n==0?0x407882:0xd5ddd9);
        put(37,0,z,3,24,3,Metal);
        put(37,-20,z,2.5,12,6,White);
        put(35.6,-20,z,1,8,1,Teal);
    }
    put(62,0,99,55,67,5,Metal);
    put(35,0,107,5,5,67,Rubber,2,90);
    // トレーの縁、仕切り、ラベル付きのボトル。
    put(87,0,104,3,54,6,Metal);
    put(56,0,104,2,54,6,Metal);
    for(int k=-1;k<=1;++k)
    {
        put(69,k*14.,109,9,9,15,White,2);
        put(69,k*14.,110,9.3,9.3,4,Teal,2);
        put(69,k*14.,117.5,6,6,2,Metal,2);
    }
}
}
