#pragma once
#include <cmath>

namespace WardOrbits
{
// LOD2の基準座標を使う。回転中心は同じ眼球の全頂点で共有する。
constexpr double HalfSpan=3.185, Forward=9.555, Level=160.745;
template<class Vector>
Vector Origin(double side)
{
    return Vector(side<0.?-HalfSpan:HalfSpan,Forward,Level);
}
template<class Vector>
Vector Position(const Vector &q, const Vector &axes)
{
    return Vector((q.Y-2.7)*axes.X,q.X*axes.Y,(q.Z-147.)*axes.Z+.63*axes.X);
}
template<class Vector>
Vector Normal(const Vector &v, const Vector &axes)
{
    return Vector(v.X/axes.X,v.Y/axes.Y,v.Z/axes.Z).GetSafeNormal();
}
// 目の向きを変える間だけ元の縦横比へ戻す。法線は逆転置で変換する。
template<class Vector, class Rotation>
Vector LookAt(const Vector &point,const Vector &pivot,const Vector &axes,const Rotation &rotation)
{
    const Vector local((point.X-pivot.X)/axes.X,(point.Y-pivot.Y)/axes.Y,(point.Z-pivot.Z)/axes.Z);
    const auto v=rotation.RotateVector(local);
    return Vector(pivot.X+v.X*axes.X,pivot.Y+v.Y*axes.Y,pivot.Z+v.Z*axes.Z);
}
inline double Lid(double side,double z,double front)
{
    // 目尻・眉・頬への影響を滑らかにゼロにする。閉じた位置は眼球中心より少し下。
    const double dx=(std::abs(side)-HalfSpan)/1.95, dz=(z-(Level-.295))/1.55;
    const double falloff=1.-dx*dx-dz*dz;
    if (falloff<=0. || front<=7.5) return 0.;
    const double visibility=front>=10.?1.:(front-7.5)/2.5;
    return visibility*falloff*(2.-falloff);
}
// 口角・口内・顎には変位を出さず、唇の稜線だけ前方へ最大0.55mm。
// 顔スキャンによる目視確認が済むまでは比較用モードでのみ有効。
inline double LipProjection(double side,double front,double z)
{
    if (std::abs(side)>=2.75 || front<=9. || z<=152.4 || z>=154.6) return 0.;
    const double x=side/2.75;
    const double d=std::abs(z-153.5)/1.1;
    const double ridge=4.*d*(1.-d);
    return .055*(1.-x*x)*(1.-x*x)*ridge*ridge*(front>=11.?1.:(front-9.)*.5);
}
inline double SurfaceWeight(double side,double front,double z)
{
    if (front<=7.5 || z<151. || z>161.) return .8;
    // 唇や鼻先では放射状の近似より実ポリゴンの法線を強く使う。
    const double nose=std::exp(-side*side/1.85-(z-156.9)*(z-156.9)/3.4);
    const double lip=std::exp(-side*side/6.8-(z-153.5)*(z-153.5)/.65);
    return .8+.15*(nose>lip?nose:lip)*(front>=10.?1.:(front-7.5)/2.5);
}
}
