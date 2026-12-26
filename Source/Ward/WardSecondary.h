#pragma once
#include <cmath>

namespace WardSecondary
{
// 臨界減衰の閉形式。フレーム間隔が変わっても定常入力への応答は変わらない。
struct Spring
{
    double Offset=0, Velocity=0;
    double Follow(double Target, double Dt, bool Enabled)
    {
        if (!Enabled || !std::isfinite(Dt) || Dt < 0. || Dt > .20 || !std::isfinite(Target))
        {
            Offset=Velocity=0.;
            return Offset;
        }
        Target=Target>1.?1.:Target< -1.?-1.:Target;
        const double Delta=Offset-Target;
        const double Factor=Velocity+20.*Delta;
        const double Decay=std::exp(-20.*Dt);
        Offset=Target+(Delta+Dt*Factor)*Decay;
        Velocity=(Velocity-20.*Dt*Factor)*Decay;
        return Offset;
    }
};
// 肘・膝の周囲だけに影響させる。手首と付け根の変位は常にゼロ。
inline double Flex(double Weight)
{
    return Weight<=0. || Weight>=1. ? 0. : 4.*Weight*(1.-Weight);
}
// 瞼はすばやく閉じ、閉じた後はゆっくり開く。
inline double Blink(double Phase)
{
    if (Phase<-.085 || Phase>.15) return 0.;
    const double T=Phase<0. ? 1.+Phase/.085 : 1.-Phase/.15;
    return T*T*(3.-2.*T);
}
}
