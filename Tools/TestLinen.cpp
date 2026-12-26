#include "../Source/Ward/WardFinishes.h"
#include "../Source/Ward/WardLinen.h"
#include <array>
#include <cassert>
#include <iostream>
#include <map>
#include <set>
#include <vector>

int main()
{
    using namespace WardLinen;
    using Position=std::pair<double,double>;
    using EdgeKey=std::pair<Position,Position>;
    std::array<std::vector<Vertex>,Sections> patches;
    std::map<Position,Vertex> welded;
    std::map<EdgeKey,int> edges;
    std::set<double> samples;
    int triangles=0,vertices=0;
    static_assert(Sections==8 && WardFinishes::ForColor(Colors[0]).Roughness>.8f);
    // 本体と縁取りの2色はマットレス生成時に登録済みのマテリアルを参照する。
    std::set<int> mattressColors;
    WardFinishes::Build([&](const WardFinishes::Piece &part){
        if(part.Zone==WardFinishes::Area::Mattress && part.Glow==0.f) mattressColors.insert(part.Color);
    });
    assert(mattressColors.count(Colors[0]) && mattressColors.count(Colors[1]));
    for(int bed=0;bed<Beds;++bed)
    {
        const double center=(bed%3-1)*530., side=bed<3?-1.:1.;
        double minimum=100., maximum=0.;
        Build(bed,center,side,[&](int section,const Vertex &p){
            assert(section==0 || section==1 || section==bed+2);
            const double x=p.X-center, y=p.Y*side-1150.;
            // ベッド柵・支柱と枕に重ならず、外縁だけをマットレスの中まで巻き込む。
            assert(std::abs(x)<=49.5 && std::abs(y)<=67 && p.Z>=81.5 && p.Z<97.);
            assert(std::abs(p.Z-Height(bed,x,y))<1e-9);
            if(std::abs(x)==49.5 || std::abs(y)==67.) assert(p.Z<82.);
            if(std::abs(x)<40. && std::abs(y)>31. && std::abs(y)<60.)
            {
                minimum=std::min(minimum,p.Z);
                maximum=std::max(maximum,p.Z);
            }
            assert(p.U>=0 && p.U<=1 && p.V>=0 && p.V<=1);
            assert(std::abs(p.NX*p.NX+p.NY*p.NY+p.NZ*p.NZ-1.)<1e-10 && p.NZ>0.);
            const auto &same=welded.emplace(Position{p.X,p.Y},p).first->second;
            assert(same.Z==p.Z && same.NX==p.NX && same.NY==p.NY && same.NZ==p.NZ);
            ++vertices;
            patches[section].push_back(p);
            return int(patches[section].size())-1;
        },[&](int section,int i,int j,int k){
            const auto &a=patches.at(section).at(i), &b=patches.at(section).at(j), &c=patches.at(section).at(k);
            const double dx=b.X-a.X,dy=b.Y-a.Y,dz=b.Z-a.Z;
            const double ex=c.X-a.X,ey=c.Y-a.Y,ez=c.Z-a.Z;
            const double nx=dy*ez-dz*ey,ny=dz*ex-dx*ez,nz=dx*ey-dy*ex;
            assert(nz<-.1);
            assert(nx*(a.NX+b.NX+c.NX)+ny*(a.NY+b.NY+c.NY)+nz*(a.NZ+b.NZ+c.NZ)<0);
            auto record=[&](const Vertex &p,const Vertex &q){
                Position from{p.X,p.Y},to{q.X,q.Y};
                if(to<from) std::swap(from,to);
                ++edges[EdgeKey{from,to}];
            };
            record(a,b);record(b,c);record(c,a);
            ++triangles;
        });
        assert(maximum-minimum>1.8 && maximum-minimum<5.);
        samples.insert(Height(bed,0.,40.));
    }
    // 溶接後の片側だけの辺は外周のみ。色の変わり目に割れや重複面が残らない。
    int boundary=0;
    for(const auto &entry:edges)
    {
        assert(entry.second==1 || entry.second==2);
        if(entry.second==1) ++boundary;
    }
    for(const auto &patch:patches) assert(!patch.empty());
    assert(boundary==2*((Columns-1)+(Rows-1))*Beds);
    assert(samples.size()==Beds && welded.size()==Points*Beds && vertices<=4000);
    assert(triangles==2*(Columns-1)*(Rows-1)*Beds && triangles<6000);
    std::cout<<"Linen: "<<vertices<<" vertices, "<<triangles<<" triangles, "<<Sections<<" sections.\n";
}
