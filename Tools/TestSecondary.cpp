#include "../Source/Ward/WardSecondary.h"
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <limits>

int main()
{
    using namespace WardSecondary;
    for (int hz : {15,30,60,90,120,240})
    {
        Spring s;
        for (int k=0;k<hz;++k) s.Advance(1./hz,1.,5.);
        assert(std::abs(s.Position-(1.-6.*std::exp(-5.)))<1.e-10);
        Motion motion;
        for(int k=0;k<60*hz;++k)
        {
            motion.Advance(1./hz,k%7?435.:2000.,k*1.7/hz,k%3?.21:0.);
            for(auto spring : {motion.Sleeve,motion.Trouser,motion.Hair})
                assert(std::abs(spring.Position)<=1. && std::isfinite(spring.Velocity));
        }
        for(int k=0;k<3*hz;++k)motion.Advance(1./hz,0.,.5,0.);
        assert(motion.Sleeve.Position==0. && motion.Trouser.Position==0. && motion.Hair.Position==0.);
    }
    Motion m;
    for(double invalid : {0.,-.1,.5,std::numeric_limits<double>::quiet_NaN()})
    {
        m.Advance(.05,435.,.15,.2);
        assert(m.Hair.Position>0.);
        m.Advance(invalid,435.,.15,.2);
        assert(m.Sleeve.Position==0. && m.Trouser.Position==0. && m.Hair.Position==0.);
    }
    for(bool leg : {false,true})
    for(double s : {164./1213.,177./1213.,181.*1.018/1213.})
    {
        for(int r=-160;r<=360;++r)
        {
            const double cm=r*s;
            auto f=Cloth(cm,s,leg,0,1.);
            auto b=Cloth(cm,s,leg,1,1.);
            assert(f.Offset==-b.Offset && f.Slope==-b.Slope);
            assert(std::abs(f.Offset)<=(leg?.18:.10)+1.e-10);
            if(r<=(leg?18:12) || r>=(leg?198:112))
                assert(f.Offset==0. && f.Slope==0.);
            if(r==(leg?18:12) || r==(leg?198:112)) continue;
            const double diff=(Cloth(cm+.00001,s,leg,0,1.).Offset-Cloth(cm-.00001,s,leg,0,1.).Offset)/.00002;
            assert(std::abs(diff-f.Slope)<1.e-7);
        }
    }
    for(int y=230;y<=750;++y)
    {
        const auto sleeve=Cloth((y-443)*.145,.145,false,0,1.,1);
        if(y<=285 || y>=336)assert(sleeve.Offset==0. && sleeve.Slope==0.);
        else assert(sleeve.Offset>0. && sleeve.Offset<=.048);
    }
    for(int p=0;p<6;++p)
    {
        assert(TipAmount(0.,p)==0.);
        double prev=0;
        for (int k=1;k<=100;++k)
        {
            double v=TipAmount(k/100.,p);
            assert(v>=prev && v<=.38);
            prev=v;
        }
    }
}
