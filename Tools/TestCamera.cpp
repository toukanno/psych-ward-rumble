#include "../Source/Ward/WardCamera.h"
#include <initializer_list>
#include <cassert>
#include <cmath>

int main()
{
    using namespace WardCamera;
    for(int sign : {-1,1})
    {
        const double s=double(sign);
        for(int bay=-1;bay<=1;++bay)
        {
            double x=bay*530.;
            assert(Allowed(x,s*610.,0.,s*245.)==1.);
            assert(Allowed(x,s*855.,0.,-s*245.)==1.);
            assert(Allowed(x-145.,s*610.,0.,s*245.)<.5);
            assert(std::abs(Allowed(x+172.,s*600.,0.,s*240.)-91./240.)<1e-9);
            assert(Allowed(x+95.,s*600.,0.,s*240.)==1.);
            assert(Allowed(x+97.,s*600.,0.,s*240.)<1.);
            assert(Allowed(x+130.,s*900.,222.,0.)<.6);
            assert(Allowed(x,s*1070.,170.,s*230.)<.5);
        }
        assert(Allowed(0.,s*1280.,0.,s*200.)<=.013);
        assert(Allowed(0.,s*1280.,0.,-s*200.)==1.);
    }
    assert(Facing(179.,-179.,1./60.,false)==181.);
    assert(Facing(-179.,179.,1./60.,false)==-181.);
    assert(Facing(0.,95.,1./60.,false)==12.);
    assert(Facing(0.,95.,1./60.,true)==95.);
    assert(Facing(10.,20.,0.,false)==10.);
    Ray glancing{0.,0.,200.,200.};
    glancing.Box(100.,130.,1.,1.);
    assert(std::abs(glancing.Limit-.575)<1e-9);
    assert(Approach(1.,.3,.01)==.3);
    assert(Approach(.4,1.,0.)==.4);
    for(int hz : {30,60,120})
    {
        double a=.18;
        for(int i=0;i<hz;++i)a=Approach(a,1.,1./hz);
        assert(std::abs(a-Approach(.18,1.,1.))<1e-12);
    }
}
