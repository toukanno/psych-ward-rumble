#include <initializer_list>
#include "../Source/Ward/WardSeam.h"
#include "../Source/Ward/Profiles.inl"
#include <cassert>
#include <cmath>
int main()
{
    using namespace WardSeam;
    constexpr double pi=3.14159265358979323846;
    for(int job=0; job<3; ++job)
    {
        for(int portrait=0; portrait<6; ++portrait)
        {
            double height=job==0?177.:job==1?165.:181.;
            if(portrait==3) height*=.975;
            if(portrait==4) height*=1.018;
            if(portrait==5) height=164.;
            assert(std::abs(Scale(job,portrait)*1213.-height)<1e-10);
            assert(Width(portrait)==(portrait==3?32.:28.));
            // 体形補正は首の幅・奥行きと輪郭の高さを変えない。
            for(int slot=0;slot<Count;++slot)
            {
                const double scale=Scale(job,portrait);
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
    assert(Column(24,true)==-1 && Column(26,false)==-1);
    assert(Column(50,false)==-1 && Column(-1,true)==-1);
    assert(BackOfTriangle(-1,-1,-1,true));
}
