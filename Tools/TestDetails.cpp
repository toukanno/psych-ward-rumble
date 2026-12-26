// エンジン非依存の配列・座標でゲームと同じ詳細メッシュ生成コードを検査する。
#include <algorithm>
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <iostream>
#include <vector>
#include "../Source/Ward/Profiles.inl"
#include "../Source/Ward/WardBodyData.h"

namespace
{
constexpr double PI = 3.141592653589793;
struct FMath
{
    static double Cos(double x) { return std::cos(x); }
    static double Sin(double x) { return std::sin(x); }
    static double Abs(double x) { return std::abs(x); }
};
struct V
{
    double X, Y, Z;
    V(double x, double y, double z): X(x), Y(y), Z(z) {}
    V operator+(V b) const { return V(X+b.X,Y+b.Y,Z+b.Z); }
    V operator*(double scale) const { return V(X*scale,Y*scale,Z*scale); }
    double Length() const { return std::sqrt(X*X + Y*Y + Z*Z); }
    V GetSafeNormal() const { return *this * (1./Length()); }
};
struct FVector2D
{
    double X, Y;
    FVector2D(double x, double y): X(x), Y(y) {}
    FVector2D operator+(FVector2D b) const { return FVector2D(X+b.X,Y+b.Y); }
};
struct FLinearColor
{
    float R,G,B,A;
    FLinearColor(float r,float g,float b,float a): R(r),G(g),B(b),A(a) {}
    static const FLinearColor White;
};
const FLinearColor FLinearColor::White(1,1,1,1);
template<class T> struct Buffer : std::vector<T>
{
    int Num() const { return static_cast<int>(this->size()); }
    int Add(const T &value) { this->push_back(value); return Num()-1; }
    void Init(const T &value, int n) { this->assign(n, value); }
    void Append(std::initializer_list<T> values) { this->insert(this->end(),values.begin(),values.end()); }
};
struct FWardSurface
{
    Buffer<V> Vertices, Normals;
    Buffer<FLinearColor> Tint;
    Buffer<FVector2D> UV;
    Buffer<int> Indices;
};
#include "../Source/Ward/WardDetails.inl"

void Verify(int job, int id, int section, int back)
{
    constexpr int cols=18;
    const double scale=WardBody::BodyScale(id);
    const double breadth=WardBody::Select(WardBody::Breadths,id);
    const auto limb=WardBody::FitLimb(Anatomy,job,section,id);
    const V pivot(0,limb.Root*scale,(section<3 ? 955. : 577.)*scale);
    int skipped=0;
    FWardSurface s;
    for (std::size_t index=0;index<sizeof(Anatomy)/sizeof(Anatomy[0]);++index)
    {
        const auto &row=Anatomy[index];
        if(row[0]!=job || row[1]!=section) continue;
        const int y=row[2];
        if(section<3 && y>WardDetail::PalmRow){ skipped+=cols+1; continue; }
        const double raw=WardBody::UpperArmRadius(Anatomy,index);
        const auto shoe=WardBody::Shoe(row,id,limb.LastRow);
        double width=breadth*(section<3 ? raw*WardBody::HandWidth(id,y) : shoe.Width);
        double depth=section>=3 ? shoe.Depth : WardBody::WristDepth(y,raw);
        const double initialWidth=width,initialDepth=depth;
        WardDetailProfile(section,y,width,depth);
        if(section<3 ? y<=604 : y<=1144 || y>=1170)
            assert(width==initialWidth && depth==initialDepth);
        assert(width>0 && depth>0);
        for(int i=0;i<=cols;++i)
        {
            const double angle=PI*(double(i)/cols-.5+back);
            const double middle=WardBody::Midline(row)*breadth;
            const double modelRow=section<3 ? y : shoe.Row;
            const double shift=section<3 ? 0. : shoe.Shift;
            s.Vertices.Add(V((shift+depth*std::cos(angle))*scale, (middle+width*std::sin(angle))*scale-pivot.Y,
                             (WardBody::BaseRow-modelRow)*scale-pivot.Z));
            s.Normals.Add(V(0,1,0));
            s.UV.Add(FVector2D((row[3]+row[4])*.5/1254.,(y+.5)/1254.));
        }
    }
    for(int i=0;i<2;++i)
    {
        s.Vertices.Add(V(0,0,0));
        s.Normals.Add(V(0,1,0));
        s.UV.Add(FVector2D(0,0));
    }
    const int before=s.Vertices.Num();
    WardFinishDetails(s,section,back,cols,scale,pivot,job);
    assert(s.Vertices.Num()==s.Normals.Num() && s.Vertices.Num()==s.UV.Num());
    assert(s.Vertices.Num()==s.Tint.Num());
    if(section>=3)
    {
        assert(s.Vertices.Num()==before);
        int rows=0;
        for(int i=0;i<before-2;i+=cols+1)
            if(WardDetail::SockBand(s.UV[i].Y*1254.-.5)>0. && s.Tint[i].R<1.f) ++rows;
        assert(rows>=3);
        return;
    }
    if(back){ assert(s.Vertices.Num()==before); return; }
    constexpr int perDigit=WardDetail::Sides*WardDetail::Rings+1;
    assert(s.Vertices.Num()==before+5*perDigit);
    assert(s.Vertices.Num()-before < 2*skipped);
    assert(s.Indices.Num()==5*WardDetail::Sides*(2*(WardDetail::Rings-1)+1)*3);
    for(int i : s.Indices) assert(i>=before && i<s.Vertices.Num());
    for(int d=0;d<5;++d)
    {
        const int row = before - 2 - (d == 0 ? 5 : 2)*(cols+1);
        const V origin=(s.Vertices[row]+s.Vertices[row+cols])*.5;
        const double depth=s.Vertices[row+cols/2].X-origin.X;
        const double width=s.Vertices[row+cols].Y-origin.Y;
        // 各指の付け根は元の手に埋まり、開いた端が外に露出しない。
        for(int k=0;k<WardDetail::Sides;++k)
        {
            const auto base=s.Vertices[before+d*perDigit+k];
            const auto radius=std::hypot((base.X-origin.X)/depth, (base.Y-origin.Y)/width);
            assert(radius<.99);
        }
        int nails=0;
        for(int i=before+d*perDigit;i<before+(d+1)*perDigit;++i)
        {
            const auto v=s.Vertices[i];
            assert(std::isfinite(v.Length()) && std::abs(s.Normals[i].Length()-1.)<1e-8);
            assert(s.UV[i].X>0 && s.UV[i].X<1 && s.UV[i].Y>0 && s.UV[i].Y<1);
            if(s.Tint[i].R==1.f) ++nails;
        }
        assert(nails==6);
    }
    auto tip=[&](int i){ return s.Vertices[before+(i+1)*perDigit-1]; };
    assert(tip(2).Z<tip(3).Z && tip(3).Z<tip(1).Z && tip(1).Z<tip(4).Z);
    assert(tip(0).X>tip(1).X && tip(1).X>tip(2).X && tip(2).X>tip(3).X && tip(3).X>tip(4).X);
}
}
int main()
{
    for(int job=0;job<3;++job)
        for(int portrait=0;portrait<6;++portrait)
            for(int section=1;section<=4;++section)
                for(int back=0;back<2;++back) Verify(job,portrait,section,back);
    std::cout<<"Hand and sock profiles passed for 144 surface halves.\n";
}
