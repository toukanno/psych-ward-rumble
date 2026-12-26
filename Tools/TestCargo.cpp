#include "../Source/Ward/WardCargo.h"
#include "../Source/Ward/WardCorridor.h"
#include <cassert>
#include <iostream>
#include <limits>

int main()
{
    using namespace WardCargo;
    static constexpr double Bad = std::numeric_limits<double>::quiet_NaN();
    for (int j=0; j<Count; ++j)
    {
        // 荷台の取っ手・仕切り・ボトルに積み荷の外周が入らないこと。
        WardCorridor::Build(WardCorridor::Group::Trolley, [j](const WardCorridor::Piece &p) {
            const double width = p.Roll == 90. ? p.Height : p.Width;
            const double height = p.Roll == 90. ? p.Width : p.Height;
            assert(std::abs(p.X-TrayX) >= .5*p.Depth+8.5 ||
                   std::abs(p.Y) >= .5*width+23.5 ||
                   std::abs(p.Z-TrayZ(j)) >= .5*height+8.);
        });
        assert(Sample(j,0.,165.).Z == TrayZ(j));
        assert(Sample(j,Bad,165.).Scale == 0.);
        assert(Sample(j,Lifetime,165.).Scale == 0.);
        assert(Sample(j,-.01,165.).Scale == 0.);
        for (double height : {158., 165., 185., Bad})
        {
            bool expired = false;
            for (int step=0; step<=1300; ++step)
            {
                const auto p = Sample(j,step*.001,height);
                if (p.Scale == 0.) expired = true;
                if (expired) assert(p.Scale == 0.);
                else
                {
                    assert(p.Scale>0. && p.Scale<=1.);
                    assert(p.Reach>=0. && p.Reach<=1.);
                    assert(p.Z>=8.-1.e-10 && p.Z<260.);
                }
            }
            assert(expired);
        }
        const auto blocked = Choose(j,[](double,double){return 0.;});
        assert(blocked.Distance==0.);
        const auto corner = Choose(j,[](double angle,double range){
            return std::abs(angle)>150. ? range*.9 : 2.;
        });
        assert(std::abs(corner.Angle)>150. && corner.Distance<=ReachLimit);
        assert(Choose(j,[](double,double){return Bad;}).Distance==0.);
    }
    // 前2個の着地後に、色の違う最後の枕が元の頭上に戻る。
    assert(Sample(0,.81,165.).Z==8.);
    assert(Sample(1,.89,165.).Z==8.);
    assert(Sample(2,.4,165.).Reach > Sample(2,0.,165.).Reach);
    assert(Sample(2,.8,165.).Reach < Sample(2,.4,165.).Reach);
    const auto drop = Sample(2,.96,165.);
    assert(drop.Reach==0. && drop.Z==173. && drop.Scale==1.);
    assert(Fabric(2)!=Fabric(0) && Fabric(2)!=Fabric(1));
    std::cout << "Cart pillows: tray, trajectory, wall clearance, return and cleanup passed\n";
}
