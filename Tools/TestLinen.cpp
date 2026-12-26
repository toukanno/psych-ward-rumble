// 実際の6室のシーツを1つの頂点列に生成し、両側からの面の向きと寸法を確認する。
#include "../Source/Ward/WardLinen.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <vector>

struct P
{
    double x,y,z;
    P operator-(P b) const {return {x-b.x,y-b.y,z-b.z};}
    P cross(P b) const {return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    double dot(P b) const {return x*b.x+y*b.y+z*b.z;}
};
int main()
{
    using namespace WardLinen;
    std::vector<P> points,normals;
    int triangles=0;
    double minimum=0.,maximum=0.,vertical=1.;
    for(int bay=0;bay<6;++bay)
    {
        const double center=(bay%3-1)*530.,sign=bay<3?-1.:1.;
        double area=0.,sides=0.;
        int peaks[2]={},troughs[2]={};
        auto vertex=[&](double x,double y,double z,double nx,double ny,double nz){
            const double u=x-center,v=sign*y-WardInterior::SheetY;
            const P n{nx,ny,nz};
            assert(std::abs(n.dot(n)-1.)<1.e-10);
            assert(std::abs(u)<=52. && std::abs(v)<=68.);
            assert(std::abs(u)<55.-2.5 && std::abs(y)<1255.-27.);
            if(nz>0.)
            {
                assert(std::abs(v)>=27.5 && z>91. && z<93.);
                if(std::abs(v)==68. || std::abs(v)==27.5 || std::abs(u)==52.)assert(z==92.);
                minimum=std::min(minimum,z-92.);
                maximum=std::max(maximum,z-92.);
                vertical=std::min(vertical,nz);
                peaks[v>0]+=z>92.3;
                troughs[v>0]+=z<91.7;
            }
            else assert(z==82. || z==92.);
            points.push_back({x,y,z});
            normals.push_back(n);
            return int(points.size())-1;
        };
        auto face=[&](int a,int b,int c){
            for(int i:{a,b,c})assert(i>=bay*Vertices && i<int(points.size()));
            const P n=(points[c]-points[a]).cross(points[b]-points[a]);
            for(int i:{a,b,c})assert(n.dot(normals[i])>0.);
            if(n.z>0.)
            {
                // 露出部をまたいで毛布の底面に重なる三角形がないこと。
                double v=sign*points[a].y-WardInterior::SheetY;
                for(int i:{b,c})assert(v*(sign*points[i].y-WardInterior::SheetY)>0.);
                area+=n.z*.5;
            }
            else sides+=std::sqrt(n.dot(n))*.5;
            ++triangles;
        };
        Build(bay,center,sign,vertex,face);
        for(int i:{0,1})assert(peaks[i]>0 && troughs[i]>0);
        assert(std::abs(area-104.*(136.-55.))<1.e-7);
        assert(std::abs(sides-2.*(104.+136.)*10.)<1.e-7);
        assert(int(points.size())==(bay+1)*Vertices && triangles==(bay+1)*Triangles);
    }
    assert(vertical>.9);
    std::printf("6 beds: %zu vertices, %d triangles, relief %.4f..%.4f cm, min normal Z %.4f\n",
                points.size(),triangles,minimum,maximum,vertical);
}
