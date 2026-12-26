#pragma once
#include "WardBodyData.h"

namespace WardDetail
{
// Profiles.inl の画像行をモデル座標の基準にする。全職種で掌の最後は660行。
constexpr int PalmRow = 660;
constexpr int Sides = 8;
constexpr int Rings = 7;
constexpr double SectionT[Rings] = {0., .34, .42, .62, .71, .80, .94};
constexpr double Radius[Rings] = {1.05, .96, 1., .86, .89, .83, .63};
constexpr double Spread[5] = {.57, .69, .23, -.23, -.69};
constexpr double Length[5] = {35., 54., 59., 55., 44.};
constexpr double Thickness[5] = {.265, .219, .225, .215, .189};
constexpr double Bend[5] = {.32, .48, .64, .82, 1.03};

inline double SockBand(double row)
{
    return WardBody::Smooth(1144.,1152.,row) * (1. - WardBody::Smooth(1161.,1170.,row));
}

inline void Profile(int section, double row, double &width, double &depth)
{
    if (section >= 3)
    {
        // ズボンと靴の間を少し絞り、履き口だけを残す。
        const double band = SockBand(row);
        width *= 1. - .17 * band;
        depth *= 1. - .15 * band;
    }
    else if (section > 0)
    {
        // 既存の前腕と掌を同じ連続断面でつなぐ。肘のウェイトを変えない。
        const double wrist = WardBody::Smooth(604.,621.,row) * (1. - WardBody::Smooth(621.,641.,row));
        const double palm = WardBody::Smooth(620.,650.,row);
        width *= 1. - .10*wrist - .23*palm;
        depth *= 1. - .095*wrist;
        depth += (24. - depth) * (.65*palm);
    }
}

struct Section
{
    double X, Y, Z, R;
    double SlopeX, SlopeY;
};

// 親指は独立した付け根から開く。残りの指は遠位・近位関節で掌側へ曲げる。
// 全寸法はモデルの輪郭座標系。左右で手の甲だけを反転する。
inline Section Finger(int finger, double side, double depth, double width, double t, double radius)
{
    const bool thumb = finger == 0;
    const double length = Length[finger] * (.68 + .32 * depth / 24.);
    const double drift = thumb ? depth * .69 : depth * .075 * Spread[finger];
    const double middle = t > .38 ? t - .38 : 0.;
    const double tip = t > .68 ? t - .68 : 0.;
    const double curl = -side * width * Bend[finger];
    const double inward = thumb ? -.16 * side * width : 0.;
    return {Spread[finger] * depth + drift * t,
            inward + curl * (.26*t + .78*middle + .76*tip),
            -length * t, depth * Thickness[finger] * radius * (thumb && t == 0. ? .76 : 1.),
            drift / length, curl * (.26 + (middle > 0. ? .78 : 0.) + (tip > 0. ? .76 : 0.)) / length};
}
}
