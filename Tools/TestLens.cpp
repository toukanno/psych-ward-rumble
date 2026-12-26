#include "../Source/Ward/WardLens.h"
#include <cassert>
#include <initializer_list>
int main()
{
    using namespace WardLens;
    for(int hz:{15,30,60,120})
    {
        double last=0.;
        for (int i=0;i<hz;++i)
        {
            const double next=Exposure(last,1./hz,3,false,false);
            assert(last<next && next<.30);
            last=next;
        }
        assert(std::abs(last-.30*(1.-std::exp(-3.)))<1e-10);
        assert(Exposure(last,.1,3,true,false)<last);
        assert(Exposure(last,.1,3,true,true)==0.);
    }
    for(int mask=0;mask<8;++mask) for(int q=0;q<3;++q)
        assert((Blur(mask&1,mask&2,mask&4,q)>0.)==(mask==3 && q==2));
}
