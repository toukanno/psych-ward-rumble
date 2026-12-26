#include "../Source/Ward/WardFabric.h"
#include "../Source/Ward/WardSeam.h"
#include "../Source/Ward/Profiles.inl"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <map>
#include <set>
#include <vector>

namespace
{
// ゲームと同じUV・巻き順・前身頃の寸法で、描画APIを使わずに分割処理を検証する。
template<class T> struct Array : std::vector<T>
{
    void Reserve(int n){this->reserve(n);}
    int Num() const{return static_cast<int>(this->size());}
    int Add(T v){this->push_back(v);return Num()-1;}
};
struct V
{
    double X,Y,Z;
    V operator+(V b)const{return {X+b.X,Y+b.Y,Z+b.Z};}
    V operator*(double k)const{return {X*k,Y*k,Z*k};}
    double norm()const{return std::sqrt(X*X+Y*Y+Z*Z);}
    V GetSafeNormal()const{return *this*(1./norm());}
};
struct Surface
{
    Array<V> Vertices,Normals,UV;
    Array<float> Tint;
    Array<int> Indices;
};
Surface shirt(int portrait)
{
    Surface out;
    for(const auto &row:Anatomy)
    {
        if(row[0]!=0 || row[1]!=0 || row[2]<200 || row[2]>800)continue;
        double v=row[2],start=row[3]+6.,end=row[4]-6.;
        const double width=(row[4]-row[3])*.5;
        for(int i=0;i<=25;++i)
        {
            const double angle=3.14159265358979323846*(i/25.-.5);
            const double c=std::cos(angle),s=std::sin(angle);
            const double u=(start+end-s*(end-start))*.5;
            const double depth=std::min(87.,width*.76)*WardBody::TorsoDepth(portrait,v);
            const double breadth=WardBody::TorsoBreadth(portrait,v);
            const double y=(340.-(row[3]+row[4])*.5+s*width)*breadth;
            int n=out.Vertices.Add(V{c*depth,y,1231.-v}*WardSeam::Scale(0,portrait));
            out.Normals.Add(V{c,s*depth/(width*breadth),0.}.GetSafeNormal());
            out.UV.Add({u/1254.,(v+.5)/1254.,0.});
            out.Tint.Add(.94f);
            if(n>=26 && i>0)for(int j:{n-27,n-26,n-1,n-1,n-26,n})out.Indices.Add(j);
        }
    }
    return out;
}
using Edge=std::pair<int,int>;
std::set<Edge> borders(const Surface& mesh)
{
    std::map<Edge,int> counts;
    std::set<Edge> outer;
    const auto &idx=mesh.Indices;
    for(int k=0;k<idx.Num();k+=3)
    {
        for(int j=0;j<3;++j)
        {
            int a=idx[k+j],b=idx[k+(j+1)%3];
            assert(a>=0 && a<mesh.UV.Num() && a!=b);
            ++counts[std::minmax(a,b)];
        }
        const V a=mesh.UV[idx[k]],b=mesh.UV[idx[k+1]],c=mesh.UV[idx[k+2]];
        const double area=(b.X-a.X)*(c.Y-a.Y)-(b.Y-a.Y)*(c.X-a.X);
        assert(area<-1.e-11);
    }
    for(auto &[pair,n]:counts)
    {
        assert(n==1 || n==2);
        if(n==1)outer.insert(pair);
    }
    return outer;
}
}

int main()
{
    using namespace WardFabric;
    for(int p=0;p<6;++p)
    {
        auto m=shirt(p);
        const Surface before=m;
        auto edges=borders(m);
        Fit(m,WardSeam::Scale(0,p));
        assert(borders(m)==edges);
        assert(m.Normals.Num()==m.Vertices.Num() && m.UV.Num()==m.Vertices.Num() && m.Tint.Num()==m.UV.Num());
        int extra=m.Vertices.Num()-before.Vertices.Num();
        assert(extra>0 && extra<800 && m.Indices.Num()-before.Indices.Num()==6*extra);
        double peak[4]={},ridge=0.,low=0.,seam=0.;
        for(int i=0;i<m.UV.Num();++i)
        {
            const double u=m.UV[i].X*1254.-.5,v=m.UV[i].Y*1254.-.5;
            const double h=Height(u,v);
            assert(h>=-1.15 && h<=1.55);
            assert(std::abs(m.Normals[i].norm()-1.)<1.e-8 && m.Tint[i]==.94f);
            if(i<before.UV.Num())
            {
                assert(before.UV[i].X==m.UV[i].X && before.UV[i].Y==m.UV[i].Y);
                assert(before.Vertices[i].Y==m.Vertices[i].Y && before.Vertices[i].Z==m.Vertices[i].Z);
                if(v<289. || v>=640.)assert(before.Vertices[i].X==m.Vertices[i].X);
            }
            for(int b=0;b<4;++b)
                if(std::abs(u-ButtonU)<3. && std::abs(v-ButtonRows[b])<3.)peak[b]=std::max(h,peak[b]);
            if(u<305.){ridge=std::max(ridge,h);low=std::min(low,h);}
            if(u>=390.)seam=std::max(seam,h);
        }
        for(double h:peak)assert(h>=1.44);
        assert(seam>.7 && ridge>1.4 && low<-1.);
        if(!p)std::printf("patient panel: %d + %d vertices, %d extra triangles, %zu boundary edges unchanged\n",
                         before.Vertices.Num(),extra,extra*2,edges.size());
    }
}
