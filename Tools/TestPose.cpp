#include "../Source/Ward/WardPoseData.h"
#include "../Source/Ward/WardBodyData.h"
#include "../Source/Ward/WardFaceLOD.h"
#include "../Source/Ward/WardHandData.h"
#include <cassert>
#include <cmath>
int main()
{
    using namespace WardPose;
    for(int a=0;a<Actions;++a)
    {
        assert(At(a,0)==Keys[a][0]);
        assert(At(a,.5)==Keys[a][1]);
        assert(At(a,1)==Keys[a][2]);
        assert(At(a,-1)==Keys[a][0]);
        assert(At(a,2)==Keys[a][2]);
        for(int i=0;i<=1000;++i)
        {
            auto p=At(a,i/1000.);
            for(double x:p)assert(std::isfinite(x)&&std::abs(x)<=120);
        }
        for(int i=0;i<Count;++i)
            assert(std::abs(At(a,.499999)[i]-At(a,.500001)[i])<.001);
    }
    assert(At(0,1)==At(1,0));
    assert(At(2,1)==At(3,0));
    for(int p=0;p<6;++p)
    {
        assert(WardBody::TorsoBreadth(p,200)==1);
        assert(WardBody::TorsoDepth(p,200)==1);
        assert(WardBody::HandWidth(p,610)==1);
        for(int y=200;y<=1240;++y)
        {
            assert(WardBody::TorsoBreadth(p,y)>.94&&WardBody::TorsoBreadth(p,y)<1.06);
            assert(WardBody::TorsoDepth(p,y)>.94&&WardBody::TorsoDepth(p,y)<1.06);
        }
    }
    assert(WardBody::WristDepth(570,40)==40);
    assert(WardBody::WristDepth(650,40)==32);
    for(int y=580;y<640;++y)
        assert(std::abs(WardBody::WristDepth(y+1,40)-WardBody::WristDepth(y,40))<.21);
    assert(WardBody::CollarRelief(200,1,.5)==0);
    assert(WardBody::NeckRelief(147,6,2)==0);
    assert(WardBody::NeckRelief(154,6,2)==0);
    assert(WardBody::NeckRelief(150,6,2)>0);
    assert(WardFaceLOD::Band(849,0,2)==0);
    assert(WardFaceLOD::Band(851,0,2)==1);
    assert(WardFaceLOD::Band(800,1,2)==1);
    assert(WardFaceLOD::Band(750,1,2)==0);
    assert(WardFaceLOD::Band(1500,1,0)==2);
    assert(WardFaceLOD::Band(1400,2,0)==2);
    assert(WardFaceLOD::Band(1250,2,0)==1);
    assert(WardFaceLOD::Band(1500,2,2)==1);
    assert(WardFaceLOD::Period(0)<WardFaceLOD::Period(1));
    assert(WardFaceLOD::Period(1)<WardFaceLOD::Period(2));
    for(int p=0;p<6;++p)for(int d=0;d<5;++d)
    {
        auto open=WardHand::Pose(p,d,0), closed=WardHand::Pose(p,d,2);
        assert(open.Segments==(d==0?2:3));
        assert(closed.Joint[closed.Segments].X>open.Joint[open.Segments].X);
        for(int m=0;m<3;++m)
        {
            auto hand=WardHand::Pose(p,d,m);
            for(int i=0;i<hand.Segments;++i)
            {
                auto a=hand.Joint[i],b=hand.Joint[i+1];
                double l=std::sqrt((a.X-b.X)*(a.X-b.X)+(a.Y-b.Y)*(a.Y-b.Y)+(a.Z-b.Z)*(a.Z-b.Z));
                assert(std::abs(l-WardHand::Length[d][i]*WardHand::Scale(p))<1e-9);
            }
        }
    }
}
