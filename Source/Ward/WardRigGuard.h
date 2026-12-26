#pragma once
#include <cmath>

namespace WardRigGuard
{
// Head.py と同じ並び。ゼロ回転を正規化で単位回転に置き換えてしまう前に検出する。
inline bool ValidBind(const float (&t)[7])
{
    for(float x:t) if(!std::isfinite(x))return false;
    double length2=0.;
    for(int i=3;i<7;++i)length2+=double(t[i])*t[i];
    return length2>1.e-8;
}

inline bool ValidWeight(float weight)
{
    return std::isfinite(weight) && weight>=-1.e-6f && weight<=1.000001f;
}

// 微小な丸め誤差やウェイトなしの頂点は保持し、過剰な合計だけを抑える。
inline float WeightScale(double sum)
{
    return sum>1.001?float(1./sum):1.f;
}

inline float Control(float value)
{
    if(!std::isfinite(value))return 0.f;
    return value<0.f?0.f:value>1.f?1.f:value;
}

// RigLogic の 3 並進 + 4 回転 + 3 スケール差分。非有限値や軸の反転・潰れを除外。
template<class T>
inline bool ValidOutput(const T *values)
{
    for(int i=0;i<10;++i)
        if(!std::isfinite(values[i]) || (i>=7 && values[i]<=-1.))return false;
    return true;
}
}
