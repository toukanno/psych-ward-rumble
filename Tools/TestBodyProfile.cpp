#include "../Source/Ward/WardBodyData.h"
#include "../Source/Ward/Profiles.inl"
#include <algorithm>
#include <cassert>
#include <iostream>

namespace
{
using namespace WardBody;
constexpr double Pi = 3.141592653589793;
void Near(double a, double b)
{
    assert(std::abs(a-b)<1.e-9);
}

void TestNeck(int portrait)
{
    const double standard[] = {177.,165.,181.,172.575,180.186,164.};
    const double depth[] = {4.6,6.6,6.2,4.6,4.6,4.6};
    const double scale=BodyScale(portrait);
    Near(scale*1213.,standard[portrait]);
    const auto n=FitNeck(Anatomy,portrait);
    Near(n.Pivot,depth[portrait]);
    assert(n.Thickness>=.97 && n.Thickness<=1.03);
    // 目・髪・唇は既存リグ座標のまま。首の上下を反転させない。
    Near(n.LocalZ(160.,4.),0.);
    Near(n.LocalZ(155.,-8.),0.);
    Near(n.LocalZ(150.,8.),0.);
    Near(n.LocalZ(147.,0.),(5.-n.Pivot)*.145);
    for(int i=0;i<600;++i)
    {
        const double z=147.+.01*i;
        assert(std::abs(n.LocalZ(z+.01,1.)-n.LocalZ(z,1.))<.001);
    }
    // 襟の両半面と頭部の固定頂点は別のローカル原点から同じ位置に戻る。
    for(int i=0;i<50;++i)
    {
        const double a=Pi*(i/25.-.5);
        const double b=Pi*((i%25)/25.-.5+i/25);
        const auto collar=CollarFor(portrait);
        const double width=collar.Width;
        Near((collar.Depth*std::cos(a)-6.)*scale,(collar.Depth*std::cos(b)-6.)*scale);
        Near(width*std::sin(a)*scale,width*std::sin(b)*scale);
        Near(n.Height()*scale-n.Pivot*.145*scale/.145,1031.*scale);
    }
}

// 6人×3制服の関節間隔を同一単位で比較する。年齢そのものは推定しない。
void TestBuild(int portrait, int job)
{
    const double scale=BodyScale(portrait);
    const double shoulders=std::abs(FitLimb(Anatomy,job,1,portrait).Root-
                                    FitLimb(Anatomy,job,2,portrait).Root)*scale;
    const double neck=2.*CollarFor(portrait).Width*scale;
    const double height=(BaseRow-18.)*scale;
    const double shoulderRatio=shoulders/height;
    assert(shoulders>29. && shoulders<43. && neck>7. && neck<10.);
    assert(shoulderRatio>.17 && shoulderRatio<.24);
    std::cout<<"portrait="<<portrait<<" uniform="<<job<<" height_cm="<<height
             <<" shoulders_cm="<<shoulders<<" collar_cm="<<neck
             <<" shoulder_height_ratio="<<shoulderRatio<<"\n";
}

void TestProfiles(int job)
{
    double lastFront = 0., lastBack = 0.;
    for (const auto &r : Anatomy)
    {
        if (r[0] != job || r[1] || r[2] > 225) continue;
        const double width = .5 * (r[4] - r[3]);
        const auto profile = FallbackHead(r[2], width, job);
        const double front = profile.HalfDepth + profile.Offset;
        const double back = profile.HalfDepth - profile.Offset;
        assert(front > 0 && back > 0);
        // 各スキャンで顎から喉にかけての反転や、うなじの段差を検出する。
        if (r[2] >= 162 && r[2] <= 190)
        {
            assert(front <= lastFront + .01);
            assert(std::abs(back - lastBack) < 2.);
        }
        if (r[2] == 225)
        {
            Near(profile.Offset, 0.);
            Near(profile.HalfDepth, std::fmin(87., width * .76));
        }
        lastFront = front;
        lastBack = back;
    }
    for (int row = 18; row <= 200; ++row)
    {
        double previous = -2.;
        for (int k = -90; k <= 90; ++k)
        {
            const double angle = Pi * k / 180.;
            const double u = HeadSample(row, std::sin(angle), std::cos(angle));
            assert(u > previous && std::abs(u) <= 1.);
            Near(u, -HeadSample(row, -std::sin(angle), -std::cos(angle)));
            previous = u;
        }
    }
}

void TestLimb(int job, int section, int portrait)
{
    // 元画像の補間結果を独立に固定し、左右反転と片方だけのずれを検出する。
    const double roots[][4]={{116.1,-118.6,64.5,-63.6},{115.1,-114.1,66.5,-65.5},{131.1,-130.2,66.5,-66.5}};
    const double bends[][4]={{158.9,-159.4,78.5,-76.5},{147.9,-148.1,76.7,-68.1},{175.9,-172.7,79.1,-77.6}};
    const auto limb=FitLimb(Anatomy,job,section,portrait);
    const double breadth=Select(Breadths,portrait);
    Near(limb.Root,roots[job][section-1]*breadth);
    Near(limb.Bend,bends[job][section-1]*breadth);
    const double scale=BodyScale(portrait);
    const double segment=std::hypot(limb.Bend-limb.Root,
        section<3 ? ElbowRow-ShoulderRow : KneeRow-HipRow)*scale;
    assert(section<3 ? segment>22. && segment<27. : segment>33. && segment<39.);
    double previous=0., largestLength=0., largestWidth=0.;
    int changes=0;
    for(std::size_t index=0;index<sizeof(Anatomy)/sizeof(Anatomy[0]);++index)
    {
        const auto &r=Anatomy[index];
        if(r[0]!=job || r[1]!=section) continue;
        const double raw=(r[4]-r[3])*.5;
        const double radius=UpperArmRadius(Anatomy,index);
        assert(radius>0. && std::abs(radius-raw)<=raw*.040001);
        if(section>2 || r[2]<=245 || r[2]>=430) Near(radius,raw);
        if(radius!=raw) ++changes;
        if(section<3) continue;
        auto shoe=Shoe(r,portrait,limb.LastRow);
        assert(shoe.Width>0. && shoe.Depth>shoe.Shift);
        assert(shoe.Row>previous && shoe.Row<=SoleRow);
        previous=shoe.Row;
        if(r[2]<=1170)
        {
            Near(shoe.Width,raw);
            Near(shoe.Row,r[2]);
        }
        else
        {
            largestLength=std::max(largestLength,2.*shoe.Depth*scale);
            largestWidth=std::max(largestWidth,2.*shoe.Width*breadth*scale);
        }
    }
    if(section<3)
    {
        assert(changes>0);
        return;
    }
    Near(limb.LastRow,job==0 ? 1225. : 1224.);
    Near(previous-KneeRow,320.);
    Near(previous-HipRow,571.);
    Near(BaseRow-previous,6.);
    assert(largestLength>24. && largestLength<31.);
    assert(largestWidth>8. && largestWidth<13.);
}
}

int main()
{
    for (int job = 0; job < 3; ++job) TestProfiles(job);
    for(int p=0;p<6;++p)
    {
        TestNeck(p);
        for(int job=0;job<3;++job) TestBuild(p,job);
        for(int job=0;job<3;++job)
            for(int section=1;section<=4;++section)
                TestLimb(job,section,p);
    }
    const int missing[][7]={{0,0,180,300,370,860,930}};
    Near(FitNeck(missing,0).Pivot,5.);
    Near(FitNeck(missing,0).Thickness,1.);
    std::cout<<"6 neck profiles, 72 limbs across 18 portrait/uniform pairs passed.\n";
}
