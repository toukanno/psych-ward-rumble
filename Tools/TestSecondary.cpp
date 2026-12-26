#include "../Source/Ward/WardSecondary.h"
#include <cassert>
#include <limits>
int main()
{
    using namespace WardSecondary;
    Spring Full, Sparse;
    for(int i=0;i<120;i++) Full.Follow(1.,1./120,true);
    for(int i=0;i<15;i++) Sparse.Follow(1.,1./15,true);
    assert(std::abs(Full.Offset-Sparse.Offset)<1e-10);
    assert(Full.Offset>.999);
    for(int i=0;i<10000;i++) {
        assert(std::abs(Full.Follow(8.*std::sin(i*.02),i%2?.05:.002,true))<=1.);
        assert(Flex(i/10000.)>=0. && Flex(i/10000.)<=1.);
    }
    assert(Full.Follow(1.,.1,false)==0. && Full.Velocity==0.);
    assert(Full.Follow(1.,.25,true)==0.);
    assert(Full.Follow(std::numeric_limits<double>::infinity(),.03,true)==0.);
    assert(Flex(0.)==0. && Flex(1.)==0. && Flex(.5)==1.);
    assert(Blink(-.085)==0. && Blink(0.)==1. && Blink(.15)==0.);
    assert(Blink(-.05)<Blink(.05));
}
