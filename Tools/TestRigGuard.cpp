#include "../Source/Ward/WardRigGuard.h"
#include <cassert>
#include <cmath>
#include <limits>

int main()
{
    using namespace WardRigGuard;
    constexpr float Bad=std::numeric_limits<float>::quiet_NaN();
    constexpr float Inf=std::numeric_limits<float>::infinity();
    float bind[]={0,2,150,0,0,0,1};
    assert(ValidBind(bind));
    bind[6]=0;
    assert(!ValidBind(bind));
    bind[6]=1;
    for(int i=0;i<7;++i)
    {
        float original=bind[i];
        bind[i]=Bad;
        assert(!ValidBind(bind));
        bind[i]=original;
    }
    assert(ValidWeight(0.f) && ValidWeight(.35f) && ValidWeight(1.f));
    assert(!ValidWeight(-.01f) && !ValidWeight(1.01f));
    assert(!ValidWeight(Inf) && !ValidWeight(Bad));
    assert(WeightScale(0.)==1.f && WeightScale(.25)==1.f && WeightScale(1.0001)==1.f);
    assert(std::abs(WeightScale(1.2)*1.2-1.)<1.e-6);
    assert(WeightScale(64.)==1.f/64.f);
    assert(Control(-1.f)==0.f && Control(2.f)==1.f && Control(.7f)==.7f);
    assert(Control(Inf)==0.f && Control(Bad)==0.f);
    float output[]={0,.5f,-2,0,0,0,1,-.15f,0,.05f};
    assert(ValidOutput(output));
    for(int i=0;i<10;++i)
    {
        float original=output[i];
        output[i]=Inf;
        assert(!ValidOutput(output));
        output[i]=Bad;
        assert(!ValidOutput(output));
        if(i>=7)
        {
            output[i]=-1.f;
            assert(!ValidOutput(output));
            output[i]=-2.f;
            assert(!ValidOutput(output));
        }
        output[i]=original;
    }
    assert(ValidOutput(output));
}
