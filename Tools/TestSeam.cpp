#include <initializer_list>
#include "../Source/Ward/WardSeam.h"
#include "../Source/Ward/Profiles.inl"
#include <cassert>
#include <algorithm>
#include <cstdio>
#include "../Source/Ward/WardBodyData.h"
#include <cmath>
int main()
{
    using namespace WardSeam;
    constexpr double pi=3.14159265358979323846;
    double prevPeak=0.,peak=0.,minWidth=100.,maxWidth=0.;
    for(int job=0; job<3; ++job)
    {
        for(int portrait=0; portrait<6; ++portrait)
        {
            double height=job==0?177.:job==1?165.:181.;
            if(portrait==3) height*=.975;
            if(portrait==4) height*=1.018;
            if(portrait==5) height=164.;
            assert(std::abs(Scale(job,portrait)*1213.-height)<1e-10);
            const double radius=Width(portrait),scale=Scale(job,portrait);
            minWidth=std::min(minWidth,2.*radius*scale);
            maxWidth=std::max(maxWidth,2.*radius*scale);
            assert(CollarWidth(job,radius,200.)==radius);
            double old=portrait==3?32.:28.,last=radius,lastOld=old;
            int rings=0;
            // 実測断面間の変化量をゲーム内のcmに直して比較。225行から元の肩を保つ。
            for(const auto &r:Anatomy)
            {
                if(r[0]!=job || r[1]!=0 || r[2]<=200 || r[2]>230) continue;
                const double y=r[2],photo=(r[4]-r[3])*.5;
                const double current=y<225.?CollarWidth(job,radius,y):photo;
                const double before=old+(photo-old)*WardBody::Smooth(200,217,y);
                const double breadth=WardBody::TorsoBreadth(portrait,y);
                if(y==225.)assert(CollarWidth(job,radius,y)==photo);
                if(y==230.)
                {
                    double slope=(CollarWidth(job,radius,225.)-CollarWidth(job,radius,224.9999))/.0001;
                    assert(std::abs(slope-(photo-CollarWidth(job,radius,225.))/5.)<.0001);
                }
                assert(current*breadth>last);
                peak=std::max(peak,(current*breadth-last)*scale);
                prevPeak=std::max(prevPeak,(before*breadth-lastOld)*scale);
                last=current*breadth;
                lastOld=before*breadth;
                ++rings;
            }
            assert(rings==6);
            // 体形補正は首の幅・奥行きと輪郭の高さを変えない。
            for(int slot=0;slot<Count;++slot)
            {
                const double faceAngle=pi*(slot/25.-.5);
                const double bodyAngle=pi*(slot%25/25.-.5+slot/25);
                assert(std::abs((30.*std::cos(faceAngle)-6.)*.145*(scale/.145)-
                                (30.*std::cos(bodyAngle)-6.)*scale)<1e-10);
                assert(std::abs(Width(portrait)*(std::sin(faceAngle)-std::sin(bodyAngle))*scale)<1e-10);
                assert(std::abs(1036.*scale-5.*.145*(scale/.145)-(1231.-200.)*scale)<1e-10);
            }
        }
        for(int side=3;side<=4;++side)
        {
            int n=0;
            for(const auto &row:Anatomy)
                if(row[0]==job && row[1]==side && SockRow(job,row[2]))++n;
            assert(n==3);
        }
        for(int i=0;i<Count;++i)
        {
            const int j=(i+1)%Count;
            const bool back=i>=Half;
            assert(BackOfTriangle(i,j,-1,!back)==back);
            assert(BackOfTriangle(-1,j,i,!back)==back);
            for(int slot:{i,j})
            {
                int col=Column(slot,back);
                assert(col>=0 && col<=Half);
                const auto head=Sample(job,back,std::sin(pi*(slot/25.-.5)));
                const auto body=Sample(job,back,std::sin(pi*(col/25.-.5+back)));
                assert(std::abs(head.U-body.U)<1e-12 && head.V==body.V);
                assert(head.U>0. && head.U<1. && head.V>0. && head.V<1.);
            }
        }
    }
    assert(peak<prevPeak && minWidth>8. && maxWidth<11.);
    std::printf("18 collars: width %.3f..%.3f cm; largest half-width step %.3f -> %.3f cm\n",minWidth,maxWidth,prevPeak,peak);
    // 頭側に欠けや二重の境界がある場合は一体型への切り替えが必要。
    Boundary rim;
    assert(!rim.Complete());
    for(int edge=0; edge<Count-1; ++edge)
        rim.Triangle(edge+1,-1,edge);
    assert(!rim.Complete());
    rim.Triangle(-1,Count-1,0);
    rim.Triangle(-1,-1,3);
    rim.Triangle(Count+1,-1,Count);
    assert(rim.Complete());
    rim.Triangle(0,1,-1);
    assert(!rim.Complete());
    assert(Column(24,true)==-1 && Column(26,false)==-1);
    assert(Column(50,false)==-1 && Column(-1,true)==-1);
    assert(BackOfTriangle(-1,-1,-1,true));
}
