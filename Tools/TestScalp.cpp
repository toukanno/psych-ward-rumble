#include "../Source/Ward/WardScalp.h"
#include <cmath>
#include <cassert>
struct Point
{
    double X,Y,Z;
    Point(double x,double y,double z):X(x),Y(y),Z(z){}
    Point operator+(Point b)const{return Point(X+b.X,Y+b.Y,Z+b.Z);}
    Point operator-(Point b)const{return Point(X-b.X,Y-b.Y,Z-b.Z);}
    Point operator*(double v)const{return Point(X*v,Y*v,Z*v);}
    double dot(Point b) const{return X*b.X+Y*b.Y+Z*b.Z;}
    Point cross(Point b) const{return Point(Y*b.Z-Z*b.Y,Z*b.X-X*b.Z,X*b.Y-Y*b.X);}
};
int main()
{
    using namespace WardScalp;
    Point a(5.8,-6.,157.5),b(6.7,-5.5,158.4),c(5.65,-5.75,158.2);
    for(int style=0;style<6;++style)
    {
        const Point p=Shape(a,style),q=Shape(b,style),r=Shape(c,style);
        const Point normal=(q-p).cross(r-p);
        assert(normal.dot(normal)>1.e-4);
        assert(std::abs((Shape(a+(b-a)*.4+(c-a)*.31,style)-p).dot(normal))>1.e-5);
        for(int i=0;i<=20;++i)
            for(int j=0;j<=20-i;++j)
            {
                auto anchor=Root(a,b,c,i*.05,j*.05,style);
                assert(std::abs((anchor-p).dot(normal))<1.e-12);
            }
        for(int k=-80;k<90;++k)assert(Line(k*.1,style)<=Line((k+1)*.1,style));
        assert(Line(-4.,style)==(style==2?156.1:155.));
    }
    for(int i=0;i<100;++i)
    {
        assert(Fibre(i*.01-.35,0.)<=Fibre(i*.01-.34,0.));
        assert(Fibre(1.,i*.01)>Fibre(1.,(i+1)*.01));
    }
    assert(Fibre(1.,1.)>0.);
}
