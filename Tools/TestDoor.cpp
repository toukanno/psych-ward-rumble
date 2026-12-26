#include "../Source/Ward/WardDoor.h"
#include "../Source/Ward/WardBodyData.h"
#include "../Source/Ward/WardSeam.h"
#include "../Source/Ward/Profiles.inl"
#include <cassert>

int main()
{
    using namespace WardDoor;
    assert(!Solve(1.,2.,4.).Valid && !Solve(1.,1.,0.).Valid);
    for(int job=0;job<3;++job)
    {
        int matched=0;
        for(const auto& row:Anatomy)
            if(row[0]==job && row[1]==1 && row[2]==PalmRow)
            {
                const double center=job==0?340.:job==1?343.:326.;
                assert(Palm[job]==center-(row[3]+row[4])*.5);
                ++matched;
            }
        assert(matched==1);
        for(int profile=0;profile<6;++profile)
        {
            const auto a=WardApparel::Limb[job][0];
            const double w=WardBody::Breadths[profile],s=WardSeam::Scale(job,profile);
            const double u=std::hypot((a.Elbow-a.Shoulder)*w,167.)*s;
            const double l=std::hypot((Palm[job]-a.Elbow)*w,PalmRow-443.)*s;
            for(int i=0;i<=60;++i)
            {
                double y=HandleY(i/60.);
                assert(y>=HandleY((i-1)/60.) && y<=35.);
                double d=std::hypot(HandleX,y-a.Shoulder*w*s,HandleZ-955.*s);
                auto result=Solve(u,l,d);
                assert(result.Valid);
                assert(std::abs(std::hypot(result.Along,result.Down)-u)<1.e-8);
                assert(std::abs(std::hypot(d-result.Along,result.Down)-l)<1.e-8);
            }
        }
    }
}
