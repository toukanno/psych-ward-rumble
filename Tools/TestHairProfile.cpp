#include "../Source/Ward/WardHairProfile.h"
#include <cassert>
int main()
{
    using namespace WardHairProfile;
    for (int line=155; line<169; ++line)
    {
        assert(Edge(line-1.,line)==0. && Edge(line+1.,line)==1.);
        double last=0.;
        for(int k=-35;k<=85;++k)
        {
            const double e=Edge(line+k*.01,line);
            assert(e>=last && e<=1.);
            last=e;
            assert(LengthFactor(e)>=.72 && LengthFactor(e)<=1.);
            assert(Offset(e,0.)>=-.125 && Offset(e,0.)<=-.09);
            assert(Offset(e,1.)==-.09);
            double r=1.01;
            for(int v=0;v<8;++v)
            {
                const double next=RadiusFactor(v/7.,e);
                assert(next>0. && next<r);
                r=next;
            }
        }
    }
}
