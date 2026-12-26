#pragma once
#include "WardSeam.h"

// 頭と接する輪郭から肩までは元の全頂点を使う。
// 胸より下は原画の各行、両脇、前後の境界を維持し、横の分割だけを減らす。
namespace WardTorsoLOD
{
constexpr int Ring=WardSeam::Half+1;
constexpr int Sparse[]={0,2,4,6,8,10,12,13,15,17,19,21,23,25};
constexpr int LightCols=sizeof(Sparse)/sizeof(Sparse[0]);
static_assert(Ring==26 && Sparse[LightCols-1]==Ring-1,"Check torso half-ring topology");

constexpr bool UseReduced(int quality,int band,bool available,bool preview)
{
    return available && (preview || (quality==0 && band==2));
}

// 呼び出し元から前身頃の凹凸追加前の面を受け取る。首側は開放し、裾のふたは元の中心を使う。
template<class Surface>
bool Build(const Surface &source,int rows,Surface &out)
{
    const int center=rows*Ring;
    if(rows<2 || center+1!=source.Vertices.Num() || source.UV.Num()!=center+1 ||
       source.Normals.Num()!=center+1 || source.Tint.Num()!=center+1 ||
       out.Vertices.Num() || out.Indices.Num() || out.Normals.Num() || out.UV.Num() || out.Tint.Num())return false;
    auto count=[&](int row){
        // 首の第1行は表裏で調整したUVを持つため、行数でも保護する。
        return row<2 || source.UV[row*Ring].Y*1254.-.5<344.5 ? Ring : LightCols;
    };
    auto column=[](int n,int index){return n==Ring?index:Sparse[index];};
    int vertices=1;
    for(int row=0;row<rows;++row)vertices+=count(row);
    if(vertices>=center+1)return false;
    out.Vertices.Reserve(vertices);
    out.UV.Reserve(vertices);
    out.Normals.Reserve(vertices);
    out.Tint.Reserve(vertices);
    out.Indices.Reserve(6*vertices);
    auto copy=[&](int index){
        out.Vertices.Add(source.Vertices[index]);
        out.UV.Add(source.UV[index]);
        out.Normals.Add(source.Normals[index]);
        out.Tint.Add(source.Tint[index]);
    };
    auto tri=[&](int a,int b,int c){out.Indices.Add(a);out.Indices.Add(b);out.Indices.Add(c);};
    int prev=0,upper=0;
    for(int row=0;row<rows;++row)
    {
        const int n=count(row),base=out.Vertices.Num();
        for(int j=0;j<n;++j)copy(row*Ring+column(n,j));
        if(row)
        {
            // 26点から14点に移る帯も両行の全辺を一度ずつ使う。同じ列では元の対角線を維持。
            int a=0,b=0;
            while(a<upper-1 || b<n-1)
            {
                if(b==n-1 || (a<upper-1 && column(upper,a+1)<=column(n,b+1)))
                {
                    tri(prev+a,prev+a+1,base+b);
                    ++a;
                }
                else
                {
                    tri(base+b,prev+a,base+b+1);
                    ++b;
                }
            }
        }
        prev=base;
        upper=n;
    }
    const int end=out.Vertices.Num();
    copy(center);
    for(int i=0;i<upper-1;++i)tri(end,prev+i,prev+i+1);
    return true;
}
}
