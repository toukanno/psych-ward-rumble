#include "../Source/Ward/WardFinishes.h"
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <map>
#include <tuple>

int main()
{
    using namespace WardFinishes;
    static_assert(ForColor(TileA).Metallic==0.f && ForColor(TileB).Metallic==0.f);
    static_assert(ForColor(Brushed).Metallic>.8f && ForColor(Brushed).Roughness>.2f);
    static_assert(ForColor(Brushed).Roughness<ForColor(TileA).Roughness);
    static_assert(ForColor(TileA).Roughness<ForColor(TileB).Roughness);
    static_assert(ForColor(TileB).Roughness<ForColor(0x9cad9f).Roughness);
    static_assert(ForColor(0x9cad9f).Roughness<ForColor(0xeee9da).Roughness);
    static_assert(ForColor(Linen).Roughness>.8f);
    assert(PaintKey(Brushed,.025f)!=PaintKey(Brushed,.02f));
    assert(PaintKey(TileA,0.f)!=PaintKey(TileB,0.f));
    // 形状、塗り、発光、所属アクターが異なる部品を同じグループに混ぜない。
    std::map<std::uint64_t,std::tuple<int,float,int,bool>> groups;
    std::map<std::uint64_t,std::tuple<int,float>> paints;
    std::array<int,6> beds{};
    int ceiling=0, lights=0, slats=0, pipe=0, reception=0, total=0;
    Build([&](const Piece &p){
        ++total;
        assert(p.Depth>0 && p.Width>0 && p.Height>0);
        assert(p.Shape>=0 && p.Shape<=2 && p.Color>=0 && p.Color<=0xffffff);
        assert(std::isfinite(p.Glow) && p.Glow>=0);
        const auto batch=std::make_tuple(p.Color,p.Glow,p.Shape,p.Overhead());
        const auto paint=std::make_tuple(p.Color,p.Glow);
        assert(groups.emplace(p.Batch(),batch).first->second==batch);
        assert(paints.emplace(PaintKey(p.Color,p.Glow),paint).first->second==paint);
        if (p.Zone==Area::Ceiling)
        {
            ++ceiling;
            if (p.Glow==3.8f) ++lights;
            if (p.Color==Grille) ++slats;
            assert(p.Overhead() && p.Z-p.Height*.5>340);
        }
        if (p.Zone==Area::Pipe)
        {
            ++pipe;
            const double halfZ=.5*(p.Roll==90 ? p.Width:p.Height);
            assert(p.Overhead() && p.Z-halfZ>320 && p.Z+halfZ<=362);
            if (p.Shape==2) assert(p.Roll==90);
        }
        if (p.Zone==Area::Mattress)
        {
            const int column=int(std::round(p.X/530.));
            assert(column>=-1 && column<=1);
            ++beds[column+1+(p.Y>0?3:0)];
            assert(!p.Overhead() && std::abs(p.X-column*530)+p.Depth*.5<=57.5);
            assert(std::abs(std::abs(p.Y)-1185)+p.Width*.5<=110.5);
            assert(p.Z-p.Height*.5>=62 && p.Z+p.Height*.5<=82);
        }
        if (p.Zone==Area::Reception)
        {
            ++reception;
            assert(!p.Overhead() && p.X-p.Depth*.5>850 && p.X+p.Depth*.5<926);
        }
    });
    for(int count:beds) assert(count==8);
    assert(ceiling==269 && lights==50 && slats==110);
    assert(pipe>0 && reception>0 && groups.size()<=24 && paints.size()<=18);
    std::cout<<"Ward fixtures: "<<total<<" instances, "<<groups.size()<<" batches, "
             <<paints.size()<<" paint keys.\n";
}
