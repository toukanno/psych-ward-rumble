#pragma once
#include <algorithm>
#include <cmath>

namespace WardCombat
{
// Normalized time of first contact on a finite segment, or 2 for a miss.
inline double FirstContact(double px, double py, double pz, double dx, double dy, double dz, double radius)
{
    const double c = px*px + py*py + pz*pz - radius*radius;
    if (c <= 0) return 0;
    const double a = dx*dx + dy*dy + dz*dz;
    if (a <= 1e-12) return 2;
    const double b = px*dx + py*dy + pz*dz;
    const double discriminant = b*b - a*c;
    if (b >= 0 || discriminant < 0) return 2;
    const double t = (-b - std::sqrt(discriminant))/a;
    return t >= 0 && t <= 1 ? t : 2;
}
constexpr bool Vulnerable(bool hidden, float wait, float safe, float dash)
{
    return !hidden && wait <= 0 && safe <= 0 && dash <= 0;
}
constexpr double TargetCost(double distance, bool visible, bool protectedTarget, bool previous,
                            int alliesTargeting, bool autoControlled)
{
    return distance + (visible ? 0 : 5000) + (protectedTarget ? 2100 : 0)
         - (previous ? 95 : 0) + (autoControlled ? alliesTargeting * 220 : 0);
}
constexpr double SpawnCost(double enemyDistance, double allyDistance)
{
    return std::min(enemyDistance, 1200.) + std::min(allyDistance, 250.) * 1.5 - (allyDistance<103 ? 2000 : 0);
}
// Lounge furniture is a pair of symmetric islands; the central lane remains open.
constexpr bool LoungeBlocked(double x, double y, double margin)
{
    const double ax = x < 0 ? -x : x;
    const double ay = y < 0 ? -y : y;
    return ax > 340-margin && ax < 540+margin && ay < 115+margin;
}
}
