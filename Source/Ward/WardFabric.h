#pragma once
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include "WardBodyData.h"

// 患者衣の表面。位置は Scan0 の画素中心、起伏は人体の断面と同じ原画単位。
// 印刷済みの模様や留め具を重ね描きせず、前身頃の同じ面をわずかに変形させる。
namespace WardFabric
{
constexpr double ButtonRows[]={298.,369.5,442.,514.};
constexpr double ButtonU=350.5;
inline double Welt(double u){return 341.5+.138*(u-391.);}
inline double Band(double x,double a,double b,double fade)
{
    return WardBody::Smooth(a,a+fade,x)*(1.-WardBody::Smooth(b-fade,b,x));
}
inline double Height(double u,double v)
{
    if(u<=244. || u>=436. || v<=289. || v>=640.)return 0.;
    double h=0.;
    if(u>343. && u<358.)
        for(double row:ButtonRows)
        {
            const double dx=u-ButtonU,dy=v-row,r2=dx*dx+dy*dy;
            if(r2<36.)h+=1.45*(1.-WardBody::Smooth(5.,36.,r2));
        }
    // 胸ポケット上縁の縫い目と前立て。端を丸めて側面と襟に段差を作らない。
    h+=.78*Band(u,389.,436.,6.)*(1.-WardBody::Smooth(.25,3.4,std::abs(v-Welt(u))));
    h+=.55*Band(v,302.,640.,12.)*(1.-WardBody::Smooth(.6,4.,std::abs(u-339.-.009*(v-330.))));
    // 脇から腰に入る折り目。明るい畝と影の谷を対にして脇線より前で止める。
    if(u<304. && v>421. && v<501.)
    {
        const double t=v-457.+.34*(u-260.);
        const double crest=1.-WardBody::Smooth(0.,18.,std::abs(t-16.));
        const double groove=1.-WardBody::Smooth(0.,12.,std::abs(t));
        h+=Band(u,244.,304.,20.)*(1.55*crest-1.15*groove);
    }
    return h;
}

// 隣り合う三角形は共有辺に対して同じ判定を行う。首50点と衣服の外周には頂点を増やさない。
inline bool DetailEdge(double u,double v,int level)
{
    if(v<283. || v>646.)return false;
    if(std::abs(u-ButtonU)<(level==0?12.:8.))
        for(double row:ButtonRows)if(std::abs(v-row)<(level==0?9.:7.))return true;
    if(u>=386. && u<=437. && std::abs(v-Welt(u))<4.5)return true;
    if(level==0 && std::abs(u-340.)<6. && v>=300. && v<640.)return true;
    return level==0 && u>244. && u<304. && v>421. && v<501.;
}

// 欠けた辺を作らないよう、同じ辺の中点を一度だけ追加し、元の巻き順を保つ。
template<class Mesh>
void Refine(Mesh &mesh,int level)
{
    std::unordered_map<std::uint64_t,int> splits;
    decltype(mesh.Indices) output;
    output.Reserve(mesh.Indices.Num());
    auto split=[&](int a,int b)
    {
        const auto uv=(mesh.UV[a]+mesh.UV[b])*.5;
        const double du=(mesh.UV[a].X-mesh.UV[b].X)*1254.;
        const double dv=(mesh.UV[a].Y-mesh.UV[b].Y)*1254.;
        // 5画素以下の辺は元から十分に細かい。横方向に広い面だけを優先する。
        if(du*du+dv*dv<=25.01)return -1;
        if(!DetailEdge(uv.X*1254.-.5,uv.Y*1254.-.5,level))return -1;
        if(a>b)std::swap(a,b);
        const auto key=(std::uint64_t(a)<<32)|std::uint32_t(b);
        const auto found=splits.find(key);
        if(found!=splits.end())return found->second;
        const int index=mesh.UV.Add(uv);
        mesh.Vertices.Add((mesh.Vertices[a]+mesh.Vertices[b])*.5);
        mesh.Normals.Add((mesh.Normals[a]+mesh.Normals[b]).GetSafeNormal());
        mesh.Tint.Add((mesh.Tint[a]+mesh.Tint[b])*.5f);
        splits.emplace(key,index);
        return index;
    };
    auto tri=[&](int a,int b,int c){output.Add(a);output.Add(b);output.Add(c);};
    for(int t=0;t<mesh.Indices.Num();t+=3)
    {
        int a=mesh.Indices[t],b=mesh.Indices[t+1],c=mesh.Indices[t+2];
        int p=split(a,b),q=split(b,c),r=split(c,a);
        if(p<0 && q<0 && r<0){tri(a,b,c);continue;}
        if(p>=0 && q>=0 && r>=0){tri(a,p,r);tri(p,b,q);tri(r,q,c);tri(p,q,r);continue;}
        // 1本の時は ab、2本の時は ab と bc が分割済みになるよう循環させる。
        while(p<0 || r>=0)
        {
            const int start=a,first=p;
            a=b;b=c;c=start;
            p=q;q=r;r=first;
        }
        tri(a,p,c);
        if(q<0)tri(p,b,c);
        else {tri(p,b,q);tri(p,q,c);}
    }
    mesh.Indices=std::move(output);
}

template<class Mesh>
void Fit(Mesh &mesh,double scale)
{
    // 人物生成時のみ。三角形の追加はボタンと胸ポケットの周囲2段、前立てと脇1段まで。
    for(int level=0;level<2;++level)Refine(mesh,level);
    for(int i=0;i<mesh.UV.Num();++i)
    {
        const double u=mesh.UV[i].X*1254.-.5,v=mesh.UV[i].Y*1254.-.5;
        if(v<288. || v>641. || u<243. || u>437.)continue;
        mesh.Vertices[i].X+=Height(u,v)*scale;
        // 前面では画像の右が -Y、下が -Z。中央差分で既存の布面法線に傾きを足す。
        auto &n=mesh.Normals[i];
        n.Y+=n.X*(Height(u+.5,v)-Height(u-.5,v));
        n.Z+=n.X*(Height(u,v+.5)-Height(u,v-.5));
        n=n.GetSafeNormal();
    }
}
}
