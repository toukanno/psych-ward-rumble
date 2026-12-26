#include "../Source/Ward/WardApparel.h"
#include "../Source/Ward/WardBodyData.h"
#include "../Source/Ward/WardSeam.h"
#include "../Source/Ward/Profiles.inl"
#include "../Source/Ward/Locomotion.inl"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>
#include <vector>

namespace
{
constexpr double Rad=3.14159265358979323846/180.;
struct Point
{
    double X,Y,Z;
    Point pitch(double degrees)const
    {
        double c=std::cos(degrees*Rad),s=std::sin(degrees*Rad);
        return {X*c-Z*s,Y,X*s+Z*c};
    }
    Point roll(double degrees)const
    {
        double c=std::cos(degrees*Rad),s=std::sin(degrees*Rad);
        return {X,Y*c+Z*s,-Y*s+Z*c};
    }
};

double center(int job,int section,int y)
{
    int prev=-1;
    double earlier=0.;
    for(const auto &r:Anatomy)
    {
        if(r[0]!=job || r[1]!=section)continue;
        double mid=(job==0?340.:job==1?343.:326.)-.5*(r[3]+r[4]);
        if(r[2]==y)return mid;
        if(r[2]>y)
        {
            if(prev<0)
            {
                assert(job==2 && section>=3 && y==654);
                return section==3?62.:-62.;
            }
            return earlier+(mid-earlier)*(y-prev)/(r[2]-prev);
        }
        prev=r[2];earlier=mid;
    }
    assert(false);
    return 0.;
}

std::vector<Point> sole(int job,int foot,double breadth)
{
    std::vector<Point> out;
    int last=-1;
    for(const auto &r:Anatomy)
    {
        if(r[0]!=job || r[1]!=3+foot || r[2]<1140)continue;
        last=r[2];
        const double radius=.5*(r[4]-r[3]);
        const double width=radius*breadth;
        const double side=center(job,3+foot,last)*breadth;
        const double curve=WardBody::Smooth(1150,1210,last);
        for(int ring=-1;ring<2;++ring)
        {
            if(ring!=-1 && last!=WardApparel::LastRow[job])continue;
            double half=width;
            if(ring!=-1)
            {
                auto band=WardApparel::Sole[job][foot][ring];
                half=std::min(width,.5*(band.FrontRight-band.FrontLeft)*breadth);
            }
            double depth=radius*1.12+curve*56-(width-half)*1.12;
            assert(half>0 && depth>0);
            double height=ring<0?1231.-last:WardApparel::SoleZ(ring);
            for(int col=0;col<2*WardApparel::LimbColumns;++col)
            {
                double angle=(180.*col/WardApparel::LimbColumns-90.)*Rad;
                out.push_back({curve*44+depth*std::cos(angle),side+half*std::sin(angle),height});
            }
        }
    }
    assert(last==WardApparel::LastRow[job]);
    assert(out.size()<=2*WardApparel::SoleVertices);
    assert(out.back().Z==0.);
    return out;
}
}
int main()
{
    int frames=0,clipped=0;
    double worst=0.;
    std::set<double> silhouettes[3];
    for(int job=0;job<3;++job)
    for(int portrait=0;portrait<6;++portrait)
    {
        const double scale=WardSeam::Scale(job,portrait);
        const double breadth=WardBody::Select(WardBody::Breadths,portrait);
        // 首から下の骨格と衣服の採寸だけを検証。髪や顔の実測値は含まない。
        assert(scale*1213.>=160. && scale*1213.<=185.);
        assert(WardBody::TorsoBreadth(portrait,200)==1.);
        assert(WardBody::TorsoBreadth(portrait,276)==breadth);
        const double span=(WardApparel::Limb[job][0].Shoulder-WardApparel::Limb[job][1].Shoulder)*breadth*scale;
        silhouettes[job].insert(span);
        std::vector<Point> feet[2];
        for(int k=0;k<2;++k)
        {
            const auto &anchor=WardApparel::Limb[job][k];
            auto verify=[&](double a,int section,int y){assert(std::abs(a-center(job,section,y))<1.e-7);};
            verify(anchor.Shoulder,k+1,276);verify(anchor.Elbow,k+1,443);verify(anchor.Wrist,k+1,629);
            verify(anchor.Hip,k+3,654);verify(anchor.Knee,k+3,905);
            const double arm=scale*(std::hypot(167.,(anchor.Shoulder-anchor.Elbow)*breadth)+
                                    std::hypot(186.,(anchor.Elbow-anchor.Wrist)*breadth));
            const double leg=scale*(std::hypot(251.,(anchor.Hip-anchor.Knee)*breadth)+326.);
            assert(arm>scale*353. && arm<scale*380.);
            assert(leg>scale*577. && leg<scale*580.);
            for(const auto &row:Anatomy)
                if(row[0]==job && row[1]==k+1 && row[2]>=275 && row[2]<=350)
                {
                    const double diameter=(row[4]-row[3])*breadth*scale;
                    assert(diameter>5. && diameter<15.);
                }
            feet[k]=sole(job,k,breadth);
        }
        auto sweep=[&](const auto &cycle)
        {
            for(const auto &frame:cycle)
            {
                double drop=0.,minimum=1.e9;
                const double lean=frame[9]*.16;
                for(int k=0;k<2;++k)
                {
                    const auto &anchor=WardApparel::Limb[job][k];
                    double hip=anchor.Hip*breadth,knee=anchor.Knee*breadth;
                    double thigh=frame[(1-k)*4],shin=frame[(1-k)*4+1]*.89;
                    drop=std::max(drop,scale*(251*std::cos(thigh*Rad)+320*std::cos((thigh+shin)*Rad)));
                    for(auto p:feet[k])
                    {
                        p.Y-=knee; p.Z-=326;
                        p=p.pitch(shin);
                        p.Y+=knee-hip; p.Z-=251;
                        p=p.roll(k?-5.:5.).pitch(thigh);
                        p.Y+=hip; p.Z+=577;
                        minimum=std::min(minimum,scale*p.roll(lean).Z);
                    }
                }
                double intended=std::max(-9.*scale/.145,drop-571.*scale)+frame[8]*.31;
                const double final=WardApparel::FloorLimit(intended,minimum);
                assert(final+minimum>=-1.e-8);
                if(intended+minimum>=0.)assert(final==intended);
                else ++clipped;
                worst=std::max(worst,final-intended);
                ++frames;
            }
        };
        sweep(WalkCycle);sweep(RunCycle);
    }
    assert(clipped>0);
    for(const auto &group:silhouettes)assert(group.size()==6);
    std::printf("%d frames checked, %d require correction, max %.3f cm, final penetration <= 1e-8 cm\n",frames,clipped,worst);
}
