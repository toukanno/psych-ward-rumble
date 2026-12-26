#include "../Source/Ward/WardPortrait.h"
#include "../Source/Ward/PortraitUV.inl"
#include <cassert>
#include <iostream>

int main()
{
    using namespace WardPortrait;
    // UV0の境目は三角形単位で分かれる。UV3の側面比率は両側で同じ値にする。
    int samples=0;
    for(int id=0;id<6;++id)
    {
        const double start=(id==2 || id==4 || id==5) ? .5 : 0.;
        const auto &m=MarksById[id];
        for(double z=146.;z<=172.;z+=.25)
        {
            for(double x=-9.;x<=9.;x+=.5)
            {
                const auto back=Rear(id,x,z,Portraits[id]);
                assert(back.U>.52 && back.U<1. && back.V>0. && back.V<1.);
                for(double y=-10.;y<=14.;y+=.5)
                {
                    const auto p=Rig(id,x,y,z);
                    assert(p.FrontU>0. && p.FrontU<.42);
                    assert(p.SideU>.50 && p.SideU<1.);
                    assert(p.FrontV>start && p.FrontV<start+.5);
                    assert(p.SideV>start && p.SideV<start+.5);
                    assert(p.Side>=0. && p.Side<=1.);
                    if(std::abs(y-2.)<=2.5)assert(p.Side==1.);
                    if(std::abs(y-2.)>=6.)assert(p.Side==0.);
                    ++samples;
                }
            }
        }
        // 同じ高さの目・鼻・唇を参照し、まばたき用の肌色を上下で分ける。
        const auto eye=Rig(id,3.185,9.,160.745);
        assert(std::abs(eye.FrontV*1254.-.5-m.Eye)<1.e-7);
        assert(std::abs(eye.SideV*1254.-.5-m.SideEye)<1.e-7);
        assert(std::abs(Rig(id,0.,11.,156.2).FrontV*1254.-.5-m.Nose)<1.e-7);
        assert(std::abs(Rig(id,0.,10.,153.5).FrontV*1254.-.5-m.Lip)<1.e-7);
        assert(Rig(id,0.,9.,171.8-52.*.2).FrontV<eye.FrontV);
        assert(Rig(id,0.,9.,171.8-61.*.2).FrontV>eye.FrontV);
    }
    for(int slot=0;slot<50;++slot)
    {
        const int next=(slot+1)%50;
        const bool rear=slot>=25;
        assert(BackOfTriangle(slot,next,-1,!rear)==rear);
        assert(BackOfTriangle(-1,next,slot,!rear)==rear);
    }
    std::cout << "Projection grid checked: " << samples << " samples, 6 portraits, 50 collar edges\n";
}
