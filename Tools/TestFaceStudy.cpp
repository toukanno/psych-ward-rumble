#include "../Source/Ward/WardFaceStudy.h"
#include <cassert>

int main()
{
    using namespace WardFaceStudy;
    for(int id=0;id<6;++id)
    {
        assert(Brow(id,3.3,9,162.96)>.07);
        for(int x=0;x<=80;x++)
        {
            const double a=Brow(id,x/10.,9,162.96);
            assert(a>=0. && a<=.15 && a==Brow(id,-x/10.,9,162.96));
            assert(Brow(id,x/10.,9,160.745)==0.);
            assert(Brow(id,x/10.,9,147.)==0.);
        }
    }
    assert(Enamel(5998,1.)==0. && Enamel(7799,1.)==0.);
    assert(Enamel(6000,.9)==0. && Enamel(6000,1.)==1.);
    assert(Enamel(6000,1.2)==0. && Enamel(6000,.95)>.5);
    assert(Mouth(5998,0.,7.,153.)==0.);
    assert(Mouth(7799,0.,7.,153.)==0.);
    assert(Mouth(6200,0.,7.,147.)==0.);
    assert(Mouth(6200,0.,7.,153.)>Mouth(6200,0.,10.,153.));
    assert(Mouth(6200,5.,7.,153.)==0.);
}
