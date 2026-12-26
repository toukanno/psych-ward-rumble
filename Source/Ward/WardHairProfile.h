#pragma once
#include <cmath>
namespace WardHairProfile
{
// 悠用の七三分け。つむじから毛先に向けて流し、根元の座標は変えない。
inline double Parting(double side)
{
    return std::tanh((side+1.55)*1.7);
}
inline double Fringe(double top)
{
    return top<=161. ? 0. : top>=166. ? 1. : (top-161.)/5.;
}
// 生え際の最初の約1cmだけ短く、細くする。乱数の消費順は変えない。
inline double Edge(double z, double line)
{
    const double v=(z-line+.35)/1.2;
    if (v<=0.) return 0.;
    if (v>=1.) return 1.;
    return v*v*(3.-2.*v);
}
inline double RadiusFactor(double t,double edge)
{
    return (.64+.36*edge)*(1.-.91*t*t);
}
inline double LengthFactor(double edge)
{
    return .72+.28*edge;
}
inline double Offset(double edge,double t)
{
    // 根元を頭皮に約1mm埋め、根元の補正は毛先へ持ち越さない。
    return -.09-.035*(1.-edge)*(1.-t)*(1.-t);
}
}
