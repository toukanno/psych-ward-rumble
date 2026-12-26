#pragma once

// Engine-independent match rules; the offline test compiles this same header.
namespace WardRules
{
constexpr int WinningScore = 7;

struct RoundPreset{ int Score; int Seconds; };
constexpr RoundPreset PresetFor(int Index)
{
    return Index == 1 ? RoundPreset{3,45} : Index == 2 ? RoundPreset{10,120} : RoundPreset{7,90};
}

struct CpuTuning
{
    float Speed;
    float AttackInterval;
    float SpecialInterval;
};

constexpr CpuTuning CpuFor(int Level)
{
    return Level <= 0 ? CpuTuning{275.f, 1.18f, 10.f}
         : Level >= 2 ? CpuTuning{350.f, .78f, 6.5f}
                      : CpuTuning{308.f, .93f, 8.f};
}

constexpr bool WonOnScore(bool Practice, int Patients, int Staff, int Target = WinningScore)
{
    return !Practice && (Patients >= Target || Staff >= Target);
}
}
