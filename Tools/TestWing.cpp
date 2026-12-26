#include "../Source/Ward/WardWing.h"
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <map>
#include <tuple>

int main()
{
    using namespace WardWing;
    std::array<int,5> Counts{}, DistantCounts{};
    std::map<int,std::tuple<int,int,bool>> Batches;
    int Total=0, Details=0, SkyPanels=0, LitWindows=0, Shadows=0;
    static_assert(NearStart>0 && NearStart<NearEnd);
    Build([&](const Piece &P) {
        ++Total;
        const auto Area=static_cast<unsigned>(P.Area);
        assert(Area<Counts.size());
        ++Counts[Area];
        if (P.Detail) ++Details;
        else ++DistantCounts[Area];
        assert(P.Shape>=0 && P.Shape<=2 && P.Color>=0 && P.Color<=0xffffff);
        assert(P.Depth>0 && P.Width>0 && P.Height>0);
        assert(std::isfinite(P.Roll) && std::isfinite(P.Glow()));
        // 俯瞰から肩越しに切り替えてもカメラ境界 ±786 cm より外側に限定する。
        const double Radians=P.Roll*3.141592653589793/180.;
        const double C=std::abs(std::cos(Radians)), S=std::abs(std::sin(Radians));
        const double HalfY=.5*(P.Width*C+P.Height*S), HalfZ=.5*(P.Width*S+P.Height*C);
        assert(P.X+P.Depth*.5 < -826 && P.X-P.Depth*.5 > -1550);
        assert(std::abs(P.Y)+HalfY < 1310);
        assert(P.Z-HalfZ>=0 && P.Z+HalfZ<350);
        auto Key=std::make_tuple(P.Color,P.Shape,P.Detail);
        auto Inserted=Batches.emplace(P.Batch(),Key);
        assert(Inserted.first->second==Key);
        if(P.Area==Zone::Courtyard)
        {
            if(P.Color==Sky) { ++SkyPanels; assert(!P.Detail); }
            if(P.Color==Lamp && !P.Detail) ++LitWindows;
            if(P.Color==Shadow && !P.Detail) ++Shadows;
        }
    });
    for(unsigned I=0;I<Counts.size();++I)
    {
        assert(Counts[I]>10);
        assert(DistantCounts[I]>5);
    }
    assert(SkyPanels==1 && LitWindows>6 && Shadows>6);
    assert(Details>50 && Total<=300 && Batches.size()<=26);
    std::cout<<"West wing: "<<Total<<" instances, "<<Batches.size()<<" batches, "
             <<Details<<" detail instances subject to distance culling.\n";
}
