#include "../Source/Ward/WardExpression.h"
#include "../Source/Ward/WardFaceLOD.h"
#include "../Source/Ward/WardScalp.h"
#include "../Source/Ward/WardSeam.h"
#include "../Source/Ward/PortraitUV.inl"
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <limits>

namespace
{
struct HeadPoint
{
    double X,Y,Z;
    HeadPoint(double x,double y,double z):X(x),Y(y),Z(z){}
};
using WardExpression::Point;
bool Close(double a,double b){return std::abs(a-b)<1.e-8;}
double Distance(Point a,Point b)
{
    double x=a.X-b.X,y=a.Y-b.Y,z=a.Z-b.Z;
    return std::sqrt(x*x+y*y+z*z);
}
Point Yaw(Point p,Point centre,double t)
{
    const double dx=p.X-centre.X,dy=p.Y-centre.Y;
    return {centre.X+dx*std::cos(t)-dy*std::sin(t),centre.Y+dy*std::cos(t)+dx*std::sin(t),p.Z};
}
}

int main()
{
    using namespace WardExpression;
    for(int id=0;id<6;++id)for(int job=0;job<3;++job)
    {
        double scale=WardSeam::Scale(job,id)/.145;
        EyeFrame eye{id==3?1.11:(id==1 || id==5)?.96:1.02,
                     id==3?.98:id==4?1.065:1.,id==3?.2:id==4?1.48:.84,scale};
        // 左右の中心位置を顔面と同じ変換へ合わせ、視線回転でも各頂点間の距離が変わらない。
        auto right=eye.Center(true),left=eye.Center(false);
        assert(Close(right.X,left.X)&&Close(right.Y,-left.Y)&&Close(right.Z,left.Z));
        for(double sign:{-1.,1.})
        {
            double side=sign*3.185;
            auto centre=eye.Center(sign>0.);
            auto front=eye.Position(side,10.945,160.745);
            assert(Distance(centre,front)>1.25 && Distance(centre,front)<1.6);
            for(int i=0;i<64;++i)
            {
                double t=i*6.283185307179586/64.;
                double x=side+.72*std::cos(t), y=10.35, z=160.745+.72*std::sin(t);
                auto p=eye.Position(x,y,z);
                auto skin=WardScalp::Shape(HeadPoint(x,y,z),id);
                assert(Close(p.X,skin.X*scale)&&Close(p.Y,skin.Y*scale)&&Close(p.Z,skin.Z*scale));
                auto n=eye.Normal(x,y,z);
                assert(n.X>0. && std::isfinite(n.Y) && std::isfinite(n.Z));
                // 数値微分した接ベクトルと、変換した法線の直交性を確認する。
                auto q=eye.Position(side+.72*std::cos(t+.00001),y,160.745+.72*std::sin(t+.00001));
                assert(std::abs(n.X*(p.X-q.X)+n.Y*(p.Y-q.Y)+n.Z*(p.Z-q.Z))<1.e-9);
                for(double angle:{-.14,0.,.14})
                    assert(Close(Distance(p,front),Distance(Yaw(p,centre,angle),Yaw(front,centre,angle))));
            }
        }
        const auto &rows=Portraits[id];
        const int pixels=(id==1 || id>2)?887:1254;
        const int upper=rows[LidSkinRow(.5)][0], lower=rows[LidSkinRow(-.5)][0];
        assert(upper>0 && upper<rows[56][0] && lower>rows[57][0] && lower<pixels);
    }
    for(int actor=0;actor<6;++actor)for(int band=0;band<3;++band)
    {
        // 各更新レートで開始位相を変えても、閉じた瞬間が少なくとも1回は含まれる。
        const double cadence=WardFaceLOD::Period(band);
        const double cycle=3.48+.13*actor;
        for(int start=0;start<100;++start)
        {
            int closed=0;
            for(double t=cadence*start/100.;t<cycle;t+=cadence)
            {
                double f=Blink(t,actor,cadence);
                assert(f>=0. && f<=1. && Close(f,Blink(t+cycle,actor,cadence)));
                if(f==1.)++closed;
            }
            assert(closed>0);
        }
    }
    assert(LidFold(.42,.8,1.)==1. && LidFold(-.42,.8,1.)==1.);
    assert(LidFold(1.5,1.,1.)==0. && LidFold(0.,0.,1.)==0.);
    assert(Close(GazeOffset(179.9),GazeOffset(-179.9)));
    assert(Close(PoreU(2.,10.,0.),.5+2.*.055));
    for(int depth=-10;depth<=12;++depth)
    {
        assert(PoreU(7.,depth,1.)>PoreU(7.,depth+1.,1.));
        assert(Close(PoreU(7.,depth,1.)+PoreU(-7.,depth,1.),1.));
        assert(Close(PoreU(7.,depth,0.),.5+7.*.055));
    }
    for(int i=-180;i<=180;++i)
    {
        assert(Close(GazeOffset(i),-GazeOffset(-i)) && std::abs(GazeOffset(i))<=4.05);
        for(double radius:{.50,.525,.54})
        {
            double u=IrisUV(i*.01,radius);
            assert(u>0. && u<1. && Close(u,1.-IrisUV(-i*.01,radius)));
        }
    }
    assert(Impact(.23)==0. && Close(Impact(.19),1.) && Impact(0.)==0.);
    for(bool npc:{true,false})
    {
        assert(ThrowTension(npc?.93:.68,npc)==0.);
        assert(Close(ThrowTension(npc?.875:.625,npc),1.));
        assert(ThrowTension(npc?.68:.44,npc)==0.);
        for(int i=0;i<12000;++i)
        {
            const double t=i/60., breath=Breath(t,npc);
            assert(breath>=0. && breath<=1.);
            assert(std::abs(Breath(t+1./60.,npc)-breath)<.04);
        }
    }
    // 21チャネルの順序と、壊れたフレームで既定の表情が残ることを確認。
    float raw[21]{}, values[21]{};
    for(int i=0;i<21;++i)raw[i]=float(i)*.05f;
    assert(CaptureFrame(raw,values));
    for(int i=0;i<21;++i)assert(values[i]==raw[i]);
    raw[0]=.32f;
    raw[20]=std::numeric_limits<float>::quiet_NaN();
    assert(!CaptureFrame(raw,values) && values[0]==0.f && values[20]==1.f);
    raw[20]=2.f; raw[1]=-1.f;
    assert(CaptureFrame(raw,values) && values[20]==1.f && values[1]==0.f);
}
