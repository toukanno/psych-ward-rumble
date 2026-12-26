#include "../Source/Ward/WardTorsoLOD.h"
#include "../Source/Ward/WardFaceLOD.h"
#include "../Source/Ward/WardFabric.h"
#include "../Source/Ward/WardScan.h"
#include "../Source/Ward/WardBadge.h"
#include "../Source/Ward/Profiles.inl"
#include "TestSurface.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <map>
#include <set>

namespace
{
using namespace WardTest;
constexpr double Pi=3.14159265358979323846;
using Edge=std::pair<int,int>;
double largestSag=0.;
int neckChecks=0;

// 胴を組み立てる実寸・ピクセル座標と各属性を再現。肩までは26点、以降は間引く。
Surface panel(int job,int person,int back)
{
    Surface out;
    const double scale=WardSeam::Scale(job,person);
    for(const auto &r:Anatomy)
    {
        if(r[0]!=job || r[1]!=0 || r[2]<200 || r[2]>800)continue;
        const double y=r[2],a=r[3+2*back],b=r[4+2*back];
        const double radius=(r[4]-r[3])*.5,br=WardBody::TorsoBreadth(person,y);
        const double t=WardBody::Smooth(200.,217.,y);
        const double w=br*(y<225.?WardSeam::CollarWidth(job,WardSeam::Width(person),y):radius);
        const double d=(30.*(1.-t)+std::min(87.,radius*.76)*t)*WardBody::TorsoDepth(person,y);
        const double mid=((job==0?340.:job==1?343.:326.)-(r[3]+r[4])*.5)*br*t;
        const auto pad=WardScan::Inset(job,0,r[2],back!=0);
        const double u0=a+6.+pad.Left,u1=b-6.-pad.Right;
        for(int k=0;k<=25;++k)
        {
            const double angle=Pi*(k/25.-.5+back),c=std::cos(angle),s=std::sin(angle);
            const V point{d*c-6.*(1.-t)+WardBody::CollarRelief(y,c,s),mid+s*w,1231.-y};
            const auto neck=WardSeam::Sample(job,back!=0,s);
            const V uv=y==200.?V{neck.U,neck.V,0.}:
                V{((u0+u1)*.5+(back?s:-s)*(u1-u0)*.5)/1254.,(y+.5)/1254.,0.};
            const int n=out.Vertices.Add(point*scale);
            out.Normals.Add(V{c,s*d/w,0.}.GetSafeNormal());
            out.UV.Add(uv);
            out.Tint.Add(float(.80+.00001*n));
            if(n>=26 && k)for(int j:{n-27,n-26,n-1,n-1,n-26,n})out.Indices.Add(j);
        }
    }
    const int cap=out.Vertices.Num(),last=cap-26;
    out.Vertices.Add((out.Vertices[last]+out.Vertices[cap-1])*.5);
    out.Normals.Add({0.,0.,-1.});
    out.UV.Add(out.UV[last+12]);
    out.Tint.Add(1.f);
    for(int i=0;i<25;++i)for(int j:{cap,last+i,last+i+1})out.Indices.Add(j);
    return out;
}

void topology(const Surface& m,int rows)
{
    const int n=m.Vertices.Num();
    assert(n==m.Normals.Num() && n==m.UV.Num() && n==m.Tint.Num());
    std::map<Edge,int> edges;
    for(int t=0;t<m.Indices.Num();t+=3)
    {
        const int *p=m.Indices.data()+t;
        for(int i=0;i<3;++i)
        {
            int a=p[i],b=p[(i+1)%3];
            assert(a!=b && a>=0 && a<n);
            assert(++edges[Edge(a,b)]==1);
        }
        V a=m.Vertices[p[0]],u=m.Vertices[p[1]]-a,v=m.Vertices[p[2]]-a;
        V normal{u.Y*v.Z-u.Z*v.Y,u.Z*v.X-u.X*v.Z,u.X*v.Y-u.Y*v.X};
        // UEで使う元の時計回りの面と同じ向きで、面積ゼロも認めない。
        V ref=m.Normals[p[0]];
        assert(normal.X*ref.X+normal.Y*ref.Y+normal.Z*ref.Z< -1.e-7);
    }
    int open=0;
    for(const auto &e:edges)
        if(!edges.count({e.first.second,e.first.first}))++open;
    // 首の25辺、表裏の縫い合わせ、裾の中心につながる2辺だけが開いている。
    assert(open==25+2*(rows-1)+2);
    for(int i=0;i<25;i++)assert(edges.count({i,i+1})==1);
}

double minOld=1.e6,minNew=1.e6;
int badgeChecks=0;
void badge(const Surface& m,int job,int person)
{
    using namespace WardBadge;
    const auto mount=Fit(job,person);
    const double angle=mount.Yaw*Pi/180.,c=std::cos(angle),s=std::sin(angle);
    const double scale=WardSeam::Scale(job,person);
    // 各断面の法線方向への最大張り出し。原画のY=310..345は名札全体より広い。
    double contact=-1.e6;
    for(const V &point:m.Vertices)
    {
        const double x=point.X/scale,y=point.Y/scale,row=1231.-point.Z/scale;
        if(row<309.5 || row>345.5)continue;
        double outward=(x-mount.X)*c+(y-mount.Y)*s;
        contact=std::max(contact,outward);
        minNew=std::min(minNew,(Lift+Thickness*.5-outward*.145)*scale/.145);
        if(std::abs(y+48.)<3.1/.145 && std::abs(row-326.)<1.7/.145)
            minOld=std::min(minOld,((79.-x)*.145+.60)*scale/.145);
    }
    assert(std::abs(contact)<1.e-8);
    assert(Lift-Thickness*.5<0. && Lift-Thickness*.5>-.05);
    assert(StripeLift-StripeThickness*.5 < Lift+Thickness*.5);
    assert(StripeLift+StripeThickness*.5 > Lift+Thickness*.5);
    ++badgeChecks;
}

void profiles()
{
    for(int person=0;person<6;++person)
    for(int job=0;job<3;++job)
    {
        int oldTri=0,newTri=0,oldV=0,newV=0;
        std::vector<V> left,right;
        for(int back=0;back<2;++back)
        {
            Surface hi=panel(job,person,back),lo,empty;
            const int rows=(hi.Vertices.Num()-1)/26;
            assert(!WardTorsoLOD::Build(hi,rows-1,empty));
            assert(WardTorsoLOD::Build(hi,rows,lo));
            assert(!WardTorsoLOD::Build(hi,rows,lo));
            topology(lo,rows);
            if(job && !back){badge(hi,job,person);badge(lo,job,person);}
            int next=0;
            for(int row=0;row<rows;++row)
            {
                const bool dense=hi.UV[26*row].Y*1254.-.5<344.5;
                const int n=dense?26:14;
                auto col=[&](int index){return dense?index:WardTorsoLOD::Sparse[index];};
                const V a=lo.Vertices[next],b=lo.Vertices[next+n-1];
                if(back)
                {
                    assert((left[row]-b).norm()<1.e-10);
                    assert((right[row]-a).norm()<1.e-10);
                }
                else {left.push_back(a);right.push_back(b);}
                for(int j=0;j<n;++j)
                {
                    const int i=26*row+col(j);
                    if(row==0)++neckChecks;
                    assert((lo.Vertices[next]-hi.Vertices[i]).norm()==0.);
                    assert((lo.Normals[next]-hi.Normals[i]).norm()==0.);
                    assert((lo.UV[next]-hi.UV[i]).norm()==0.);
                    assert(lo.Tint[next]==hi.Tint[i]);
                    if(j>0 && col(j)-col(j-1)==2)
                    {
                        V chord=(lo.Vertices[next]+lo.Vertices[next-1])*.5;
                        largestSag=std::max(largestSag,(chord-hi.Vertices[i-1]).norm());
                    }
                    ++next;
                }
            }
            assert(next==lo.Vertices.Num()-1);
            if(job==0 && back==0)WardFabric::Fit(hi,WardSeam::Scale(job,person));
            // 凹凸を加えた通常表示と比べても、首の属性は不変。
            for(int i=0;i<26;++i)
            {
                assert((lo.Vertices[i]-hi.Vertices[i]).norm()==0.);
                assert((lo.UV[i]-hi.UV[i]).norm()==0.);
                assert((lo.Normals[i]-hi.Normals[i]).norm()==0.);
                assert(lo.Tint[i]==hi.Tint[i]);
            }
            oldV+=hi.Vertices.Num();newV+=lo.Vertices.Num();
            oldTri+=hi.Indices.Num()/3;newTri+=lo.Indices.Num()/3;
        }
        assert(newTri*10<oldTri*7 && newV*10<oldV*7);
        if(!person)std::printf("job %d: %d -> %d vertices, %d -> %d triangles\n",job,oldV,newV,oldTri,newTri);
    }
    std::printf("badge: %d staff panels, minimum face clearance at samples %.4f -> %.4f cm\n",badgeChecks,minOld,minNew);
    assert(badgeChecks==24 && minOld<0. && minNew>.25);
    assert(neckChecks==936 && largestSag<.20);
    std::printf("rim pairs %d, max omitted base vertex to chord %.5f cm\n",neckChecks,largestSag);
}
}

int main()
{
    using namespace WardTorsoLOD;
    profiles();
    int band=0;
    for(auto probe:std::vector<std::pair<double,bool>>{{1449.,false},{1450.,true},{1400.,true},{1251.,true},
            {1250.,false},{1270.,false},{1500.,true},{740.,false}})
    {
        band=WardFaceLOD::Band(probe.first,band,0);
        assert(UseReduced(0,band,true,false)==probe.second);
        assert(!UseReduced(0,band,false,false));
        assert(!UseReduced(1,band,true,false));
        assert(!UseReduced(2,band,true,false));
        assert(UseReduced(2,band,true,true));
        assert(!UseReduced(0,band,false,true));
    }
}
