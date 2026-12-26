#pragma once
#include "WardInterior.h"
#include <cmath>

namespace WardLinen
{
// シーツの露出部だけを分割。中央の毛布の底とマットレスの上面には面を重ねない。
constexpr int Columns=20, Rows=14;
constexpr double HalfWidth=WardInterior::MattressWidth*.5, End=68., Hem=WardInterior::CoverLength*.5;
constexpr double BaseZ=82., TopZ=92.;
constexpr int Vertices=2*(Columns+1)*(Rows+1)+16, Triangles=4*Columns*Rows+8;

inline double Relief(double x,double y,int bay)
{
    const double t=(std::abs(y)-Hem)/(End-Hem), u=x/HalfWidth;
    if(t<=0. || t>=1. || std::abs(u)>=1.)return 0.;
    // 両端・両脇では傾きもゼロ。寝台ごとに二筋の折れの向きと深さを少しずらす。
    const double envelope=16.*t*t*(1.-t)*(1.-t)*(1.-u*u)*(1.-u*u);
    const double skew=(bay%2?1.:-1.)*(y<0.?-1.:1.);
    const double a=(t-.38-.19*skew*u-.06*u*u-.02*(bay%3-1))/.113;
    const double b=(t-.68+.10*skew*u-.04*u*u)/.14;
    return envelope*(.96*std::exp(-a*a)-.61*std::exp(-b*b));
}

template<class Vertex,class Triangle>
void Build(int bay,double center,double sign,Vertex vertex,Triangle triangle)
{
    // UEの表面の巻き順を保ち、病棟の反対側ではY軸・法線・三角形を一緒に反転する。
    auto add=[&](double x,double y,double z,double nx,double ny,double nz){
        return vertex(center+x,sign*(WardInterior::SheetY+y),z,nx,sign*ny,nz);
    };
    auto face=[&](int a,int b,int c){
        if(sign>0.)triangle(a,b,c);else triangle(a,c,b);
    };
    for(int side=-1;side<=1;side+=2)
        for(int j=0;j<=Rows;++j)
            for(int i=0;i<=Columns;++i)
            {
                const double x=HalfWidth*(2.*i/Columns-1.);
                const double y=(side<0?-End:Hem)+(End-Hem)*j/Rows;
                const double dx=(Relief(x+.5,y,bay)-Relief(x-.5,y,bay));
                const double dy=(Relief(x,y+.5,bay)-Relief(x,y-.5,bay));
                const double nz=1./std::sqrt(1.+dx*dx+dy*dy);
                const int d=add(x,y,TopZ+Relief(x,y,bay),-dx*nz,-dy*nz,nz);
                if(i && j)
                {
                    const int a=d-Columns-2;
                    face(a,d-1,a+1);
                    face(a+1,d-1,d);
                }
            }
    auto edge=[&](double x,double y,double u,double v,double nx,double ny){
        const int a=add(x,y,TopZ,nx,ny,0.);
        const int b=add(u,v,TopZ,nx,ny,0.);
        const int c=add(x,y,BaseZ,nx,ny,0.);
        const int d=add(u,v,BaseZ,nx,ny,0.);
        face(a,b,c);
        face(c,b,d);
    };
    edge(-HalfWidth,-End,HalfWidth,-End,0.,-1.);
    edge(HalfWidth,-End,HalfWidth,End,1.,0.);
    edge(HalfWidth,End,-HalfWidth,End,0.,1.);
    edge(-HalfWidth,End,-HalfWidth,-End,-1.,0.);
}
}
