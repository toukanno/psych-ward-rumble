#include "../Source/Ward/WardOrbits.h"
#include <cassert>
#include <iostream>
#include <initializer_list>

struct V
{
    double X,Y,Z;
    V(double x,double y,double z):X(x),Y(y),Z(z){}
    V GetSafeNormal()const{
        const double n=std::sqrt(X*X+Y*Y+Z*Z);
        return {X/n,Y/n,Z/n};
    }
};
struct Turn
{
    double Angle;
    V RotateVector(V p)const
    {
        return {p.X*std::cos(Angle)-p.Y*std::sin(Angle),p.X*std::sin(Angle)+p.Y*std::cos(Angle),p.Z};
    }
};
static double Radius(V a,V p,V axes)
{
    return std::hypot((a.X-p.X)/axes.X,(a.Y-p.Y)/axes.Y,(a.Z-p.Z)/axes.Z);
}
int main()
{
    using namespace WardOrbits;
    int tests=0;
    for(double w:{.96,1.02,1.11})for(double h:{.98,1.,1.065})for(double scale:{.90,1.,1.08})
    {
        V axes(scale,w*.97*scale,h*scale);
        V left=Position(Origin<V>(-1),axes),right=Position(Origin<V>(1),axes);
        assert(left.X==right.X && left.Y==-right.Y && left.Z==right.Z);
        for(double sign:{-1.,1.})for(int i=0;i<180;++i)
        {
            const auto ref=Origin<V>(sign);
            const auto center=Position(ref,axes);
            const auto q=Position(V(ref.X+std::sin(i*.1),ref.Y+std::cos(i*.1),ref.Z+.4),axes);
            const auto r=Radius(q,center,axes);
            for(int angle=-16;angle<=16;++angle)
            {
                const Turn turn{angle*.01};
                auto p=LookAt(q,center,axes,turn);
                assert(std::abs(Radius(p,center,axes)-r)<1.e-11);
                assert(Radius(LookAt(p,center,axes,Turn{-turn.Angle}),q,axes)<1.e-11);
                const auto n=Normal(turn.RotateVector(V(std::cos(i*.1),std::sin(i*.1),.4)),axes);
                assert(std::abs(std::hypot(n.X,n.Y,n.Z)-1.)<1.e-11);
                ++tests;
            }
        }
    }
    assert(Lid(HalfSpan,Level-.295,11.)==1.);
    assert(Lid(HalfSpan,163.,11.)==0. && Lid(HalfSpan,160.,0.)==0.);
    for(int i=0;i<240;++i)
    {
        double z=145.+i*.1;
        double projection=LipProjection(0.,11.,z);
        assert(projection>=0. && projection<=.05500001);
        assert(LipProjection(3.,11.,z)==0. && LipProjection(1.,6.,z)==0.);
        double w=SurfaceWeight(0.,11.,z);
        assert(w>=.8 && w<=.95001 && (z>150. || w==.8));
        assert(Lid(3.,z,10.)==Lid(-3.,z,10.));
    }
    std::cout<<tests<<" eye rotations: symmetry, local radius, inverse recovery, unit normals passed.\n";
}
