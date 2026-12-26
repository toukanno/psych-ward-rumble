#pragma once
#include <algorithm>
#include <cmath>

namespace WardCargo
{
constexpr int Count = 3;
constexpr double ReachLimit = 110., Radius = 26.;
constexpr double Lifetime = 1.20;

// ワゴンの取っ手と仕切りの間に3個積む。上の枕だけ色を変え、戻る動きを追えるようにする。
constexpr double TrayX = 46.;
constexpr double TrayZ(int j) { return 110. + 14. * j; }
constexpr int Fabric(int j) { return j == 2 ? 0xf498ad : j == 1 ? 0xb1dfeb : 0xfff6dc; }

struct Pose
{
    double Reach, Z, Pitch, Yaw, Roll, Scale;
};

// 着地位置は衝突時に決めた1本の線分上に限定。ゲーム内の物理・乱数には依存しない。
inline Pose Sample(int j, double age, double stature)
{
    if (j < 0 || j >= Count || !std::isfinite(age) || age < 0. || age >= Lifetime) return {};
    const bool returns = j == 2;
    const double sign = j == 0 ? -1. : 1.;
    const double flight = returns ? .96 : .64 + .10*j;
    const double t = std::min(1., age/flight);
    const double head = std::clamp(std::isfinite(stature) ? stature : 165., 158., 185.);
    const double landing = returns ? head + 8. : 8.;
    const double arc = 4.*t*(1.-t);
    const double top = returns ? 85. : 104. + 10.*j;
    const double bounce = std::clamp((age-flight)/.14, 0., 1.);
    const double z = (1.-t)*TrayZ(j) + t*landing + top*arc + 4.*bounce*(1.-bounce)*9.;
    // 先に落ちる左右の枕に続き、3個目は上昇中に反転して運転手の頭上へ戻る。
    const double along = returns ? (1.-t)*(.50 + 2.85*t) : .38 + .62*t;
    const double scale = std::clamp((flight+.24-age)/.10, 0., 1.);
    return {along, z, sign*360.*t, sign*110.*t, sign*32.*arc, scale};
}

// 壁に正面から当たった場合は左右へ逃がし、角では空きのある後方へ散らす。
// clear() は各方向に枕の半径を確保したうえで使える距離を返す。
struct Path { double Angle, Distance; };
template<class Clear>
inline Path Choose(int j, Clear clear)
{
    constexpr double angles[Count][6] = {
        {-69., -102., -136., -174., 110., 53.},
        { 69.,  102.,  136.,  174.,-110.,-53.},
        {  0.,   42.,  -42.,   99., -99.,180.}
    };
    if (j < 0 || j >= Count) return {};
    const double range = j == 2 ? 82. : ReachLimit;
    Path best{};
    for (double angle : angles[j])
    {
        const double distance = clear(angle,range);
        if (std::isfinite(distance) && distance > best.Distance)
            best = {angle, std::min(range,distance)};
        if (best.Distance >= .8*range) break;
    }
    return best;
}
}
