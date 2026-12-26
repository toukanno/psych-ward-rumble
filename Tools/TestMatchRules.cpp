// Validate the exact constants and score predicate used by WardMode.cpp.
#include "../Source/Ward/MatchRules.h"
#include <cassert>
#include <iostream>

int main()
{
    using namespace WardRules;
    constexpr auto Easy = CpuFor(0);
    constexpr auto Normal = CpuFor(1);
    constexpr auto Hard = CpuFor(2);
    static_assert(Normal.Speed == 308.f && Normal.AttackInterval == .93f && Normal.SpecialInterval == 8.f);
    static_assert(Easy.Speed < Normal.Speed && Normal.Speed < Hard.Speed);
    static_assert(Easy.AttackInterval > Normal.AttackInterval && Normal.AttackInterval > Hard.AttackInterval);
    static_assert(Easy.SpecialInterval > Normal.SpecialInterval && Normal.SpecialInterval > Hard.SpecialInterval);
    static_assert(CpuFor(-1).Speed == Easy.Speed && CpuFor(99).Speed == Hard.Speed);

    // Test both sides at and above the threshold, including practice mode and ties.
    for (int Patients = 0; Patients <= 10; ++Patients)
        for (int Staff = 0; Staff <= 10; ++Staff)
        {
            assert(!WonOnScore(true, Patients, Staff));
            assert(WonOnScore(false, Patients, Staff) == (Patients >= 7 || Staff >= 7));
        }
    static_assert(PresetFor(0).Score==7 && PresetFor(0).Seconds==90);
    static_assert(PresetFor(1).Score==3 && PresetFor(1).Seconds==45);
    static_assert(PresetFor(2).Score==10 && PresetFor(2).Seconds==120);
    for (int preset=0;preset<3;++preset)
        for(int a=0;a<12;++a)for(int b=0;b<12;++b)
            assert(WonOnScore(false,a,b,PresetFor(preset).Score)==(a>=PresetFor(preset).Score||b>=PresetFor(preset).Score));
    std::cout << "CPU tuning and 674 score cases passed\n";
}
