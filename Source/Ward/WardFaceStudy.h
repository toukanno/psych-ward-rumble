#pragma once
#include <cmath>

// 生成済み LOD2 の候補範囲を比較撮影に限定して使う。顔全体や首には適用しない。
namespace WardFaceStudy
{
inline double Brow(int Id, double X, double Y, double Z)
{
    const double Side=std::abs(X);
    if (Y<=6. || Side<1. || Side>5.85 || Z<161.85 || Z>163.95) return 0.;
    constexpr double Density[]={.12,.09,.15,.14,.10,.08};
    const double Arc=162.96-.11*(Side-3.3)*(Side-3.3);
    const double Vertical=(Z-Arc)/.38, Horizontal=(Side-3.3)/1.98;
    return Density[Id>=0 && Id<6 ? Id : 0]*std::exp(-Vertical*Vertical-Horizontal*Horizontal);
}
// 顔・眼球・舌を除く。歯専用のジョイントが無い場合は元の材質を保つ。
inline double Enamel(int index,double weight)
{
    if (index<5999 || index>=7799 || !std::isfinite(weight) || weight<=.90 || weight>1.0001)
        return 0.;
    return weight>=.99 ? 1. : (weight-.90)/.09;
}
inline double Mouth(int Index, double X, double Y, double Z)
{
    // 眼球・顔表面を除外。正確な歯列や舌の区別は実アセット確認待ち。
    if (Index<5999 || Index>=7799 || std::abs(X)>3.65 || Y<3. || Y>11. || Z<151. || Z>156.) return 0.;
    return .78-.46*(Y-3.)/8.;
}
}
