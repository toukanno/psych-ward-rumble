#pragma once
#include <cmath>

// Restrained silhouette variations around the existing photographed body profiles.
// The matching 200-row neck ring must be unchanged for every portrait.
namespace WardBody
{
// 楕円を二分した左右端は、片側差分を使わず両パネルで端の接線を共有する。
constexpr double EdgeTangentX(bool first,bool back){return first!=back ? 1. : -1.;}
constexpr double Breadths[]={1.00,.975,1.025,1.040,1.015,.965};
constexpr double Depths[]={1.00,.985,1.025,1.020,.995,.975};
constexpr double Hands[]={1.00,.980,1.020,1.015,1.005,.975};
inline double Select(const double (&values)[6],int portrait)
{
    return values[portrait>=0&&portrait<6?portrait:0];
}
inline double Smooth(double lo,double hi,double x)
{
    double t=(x-lo)/(hi-lo);
    t=t<0?0:t>1?1:t;
    return t*t*(3-2*t);
}
inline double TorsoBreadth(int portrait,double row)
{
    return 1.+(Select(Breadths,portrait)-1.)*Smooth(200,246,row);
}
inline double TorsoDepth(int portrait,double row)
{
    return 1.+(Select(Depths,portrait)-1.)*Smooth(206,268,row);
}
inline double HandWidth(int portrait,double row)
{
    return 1.+(Select(Hands,portrait)-1.)*Smooth(610,660,row);
}
// Taper the arm depth into the palm without a step at the wrist.
inline double WristDepth(double row,double width)
{
    const double palm=width*1.48<32.?width*1.48:32.;
    return width+(palm-width)*Smooth(580.,640.,row);
}
inline double CollarRelief(double row,double front,double side)
{
    if(front<=0)return 0;
    double envelope=Smooth(205,222,row)*(1-Smooth(236,265,row));
    double ridge=std::exp(-std::pow((std::abs(side)-.52)/.24,2));
    return 1.35*envelope*ridge*front;
}
inline double NeckRelief(double z,double forward,double side)
{
    // Preserve the rim and face; very small relief on the front/lateral neck only.
    double env=Smooth(147.5,149,z)*(1-Smooth(151,153.4,z))*Smooth(2,6,forward);
    double lateral=std::exp(-std::pow((std::abs(side)-2.15)/.85,2));
    double center=std::exp(-std::pow(side/.95,2));
    return env*(.13*lateral+.075*center);
}
}
