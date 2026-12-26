#pragma once
#include <cmath>
#include "WardBodyData.h"

// 職員用の名札。制服の中心と断面の半径が変わらない310〜345行の範囲に収める。
namespace WardBadge
{
struct Mount { double X,Y,Yaw; };
constexpr double Thickness=.34, Lift=.14, StripeThickness=.14, StripeLift=.37;
inline Mount Fit(int job,int portrait)
{
    // 左胸の9列目に合わせ、楕円の法線を名札の正面にする。
    constexpr double pi=3.14159265358979323846;
    constexpr double angle=pi*(9./25.-.5);
    const double radius=job==1 ? 101. : 121.;
    const double width=radius*WardBody::TorsoBreadth(portrait,325.);
    const double depth=(job==1 ? .76*radius : 87.)*WardBody::TorsoDepth(portrait,325.);
    const double c=std::cos(angle),s=std::sin(angle);
    return {depth*c,width*s,std::atan2(s*depth,c*width)*180./pi};
}
}
