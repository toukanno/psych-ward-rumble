#pragma once
#include <cmath>
namespace WardLens
{
// 光源プリセットの切替時だけ露出をゆっくり補正。被弾の白画面や小物の発光には反応しない。
inline double Exposure(double prior, double dt, int mode, bool torch, bool reduced)
{
    if (reduced || mode < 0 || mode > 3) return 0.;
    constexpr double EV[]={0.,-.12,.09,.30};
    const double target=mode==3 && torch ? .14 : EV[mode];
    if(!std::isfinite(dt) || !std::isfinite(prior) || dt<0.) return target;
    return target+(prior-target)*std::exp(-3.*(dt>.2?.2:dt));
}
inline float Blur(bool enabled, bool cinematic, bool reduced, int quality)
{
    return enabled && cinematic && !reduced && quality==2 ? .12f : 0.f;
}
}
