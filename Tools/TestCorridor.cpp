#include "../Source/Ward/WardCorridor.h"
#include <cassert>
#include <iostream>
#include <limits>
#include <set>

int main()
{
    using namespace WardCorridor;
    static_assert(Opening==213. && DoorHeight==238. && BayPitch==530.);
    static_assert(Outer-Inner-Stripe==216. && Outer+24<HallEdge-75.);
    static_assert(ExamX < -786. && LeafWidth+Travel < 205.);
    // 近接・離脱・停止と演出軽減。閉じた時も診察室の外側以外に出ない。
    for(int fps : {30,60,120})
    {
        AutoDoor door;
        const double dt=1./fps;
        for(int n=0;n<fps;++n)
        {
            const double last=door.Offset();
            door.Step(0.,0.,dt,false);
            assert(door.Offset()<=last && door.Offset()>=LeafWidth*.5);
        }
        assert(door.Phase==0. && !door.OpeningNow);
        assert(!door.Step(-410.,ExamY,dt,false));
        assert(!door.Step(-650.,ExamY,0.,false));
        assert(!door.Step(-650.,ExamY,std::numeric_limits<double>::quiet_NaN(),false));
        for(int n=0;n<fps;++n)
        {
            const double last=door.Offset();
            door.Step(-650.,ExamY,dt,false);
            assert(door.Offset()>=last && door.Offset()+LeafWidth*.5<=205.);
        }
        assert(door.Phase==1. && door.OpeningNow);
        assert(!door.Step(-410.,ExamY,dt,false));
        assert(door.Step(-250.,ExamY,dt,false));
        assert(door.Step(-250.,ExamY,dt,true) && door.Phase==1.);
    }
    int wheels=0, marks=0, portals=0, total=0;
    for(Group group : {Group::Floor,Group::Header,Group::Trolley})
    {
        std::set<int> batches;
        Build(group,[&](const Piece &p){
            ++total;
            batches.insert(p.Batch());
            assert(std::isfinite(p.X) && std::isfinite(p.Y) && std::isfinite(p.Z));
            assert(p.Depth>0 && p.Width>0 && p.Height>0 && p.Shape>=0 && p.Shape<=2);
            if(group==Group::Floor)
            {
                assert(p.Z-p.Height*.5>=0 && p.Z+p.Height*.5<.5);
                if(std::abs(p.Y)==Outer)
                {
                    const double center=std::round(p.X/BayPitch)*BayPitch;
                    assert(std::abs(p.X-center)-p.Depth*.5>=Opening*.5);
                    ++marks;
                }
            }
            if(group==Group::Header)
            {
                assert(p.Z-p.Height*.5>DoorHeight+80 && p.Z+p.Height*.5<=362.);
                if(p.Color==Teal) ++portals;
            }
            if(group==Group::Trolley)
            {
                const double halfZ=.5*(p.Roll==90.?p.Width:p.Height);
                const double halfY=.5*(p.Roll==90.?p.Height:p.Width);
                assert(p.Z-halfZ>=0 && p.Z+halfZ<=118.5);
                assert(p.X-p.Depth*.5>=32.5 && p.X+p.Depth*.5<=91.);
                assert(std::abs(p.Y)+halfY<=33.5);
                if(p.Z==halfZ && p.Color==Rubber) ++wheels;
            }
        });
        assert(!batches.empty() && batches.size()<=(group==Group::Trolley?10u:2u));
        std::cout<<batches.size()<<" batches ";
    }
    assert(wheels==4 && marks==12 && portals==8);
    std::cout<<"for "<<total<<" pieces. Door range and hysteresis passed.\n";
}
