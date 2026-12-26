#pragma once

namespace WardShoulder
{
// スキャンの上腕は245行の平らな断面で始まり、歩行の回転で外縁が露出する。
// 脇側の端を動かさずに外縁だけ最大6.5画素引き込む。260行以降の形状は保持する。
inline void Fit(int section,double row,double breadth,double &middle,double &width,double &depth)
{
    if ((section!=1 && section!=2) || row<245. || row>=260. || breadth<=0.) return;
    const double t=(row-245.)/15.;
    const double inset=3.25*breadth*(1.-t*t*(3.-2.*t));
    if (width<=2.*inset) return;
    middle+=section==1 ? -inset : inset;
    depth*=(width-inset)/width;
    width-=inset;
}
// QAカメラは投球側の肩と首の間を狙う。腕が最も張り出す18番を前後から比べる。
struct ThrowShot {int Frame; double Yaw,Elevation;};
constexpr ThrowShot Shots[]={{9,57.,12.},{18,66.,19.},{25,50.,12.},{18,139.,17.}};
constexpr double ShotDistance=91., ShotFOV=42.;
constexpr double Phase(int view){return Shots[view].Frame/34.;}
constexpr double FireTime(int view){return .68-.48*Phase(view);}
} // namespace WardShoulder
