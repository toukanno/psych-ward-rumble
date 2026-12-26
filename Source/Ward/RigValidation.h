#pragma once
#include <cmath>

namespace WardRigValidation
{
// 外部リグデータは有限値と正規化可能な回転だけ許可する。
inline bool ValidTransform(const float (&T)[7])
{
    for (float V : T)
        if (!std::isfinite(V)) return false;
    double Q = 0;
    for (int I = 3; I < 7; ++I) Q += double(T[I]) * T[I];
    return Q > 1e-8 && std::isfinite(Q) && Q < 1e8;
}
inline bool ValidInfluence(int Bone, int BoneCount, float Weight)
{
    return Bone >= 0 && Bone < BoneCount && std::isfinite(Weight)
        && Weight >= 0.f && Weight <= 1.f;
}
inline bool FreshCapture(double Age)
{
    // 不正な未来時刻の入力を永続的に使用しない。
    return std::isfinite(Age) && Age >= -0.1 && Age < .75;
}
// 音声プレビューは顎と下唇だけを動かし、瞬きや感情表現はゲーム側に残す。
inline bool ApplySpeech(float (&Values)[21], float Open)
{
    if (!std::isfinite(Open) || Open < 0.f || Open > .56f) return false;
    Values[0] = Open;
    Values[10] = Values[20] = Open * .26f;
    return true;
}
inline bool Normalizable(double Sum)
{
    return std::isfinite(Sum) && Sum > 1e-6 && Sum <= 64.;
}
}
