#pragma once
#include <cmath>
#include "WardApparel.h"

namespace WardDoor
{
// 右手の665行の中心。断面と同じ幅補正と縮尺で、取っ手を追跡する。
constexpr double Palm[]={221.5,199.,231.5};
constexpr double PalmRow=665., HandleX=38., HandleZ=116.;
inline double HandleY(double t)
{
    t=t<0.?0.:t>1.?1.:t;
    return 7.+28.*t*t*(3.-2.*t);
}
struct Bend {double Along,Down; bool Valid;};
inline Bend Solve(double upper,double lower,double reach)
{
    if(!(upper>0.) || !(lower>0.) || !(reach>0.) || reach>upper+lower || reach<std::abs(upper-lower))
        return {0.,0.,false};
    const double a=(upper*upper+reach*reach-lower*lower)/(2.*reach);
    const double h=upper*upper-a*a;
    return {a,std::sqrt(h<0.?0.:h),true};
}
}
