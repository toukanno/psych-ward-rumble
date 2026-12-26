#pragma once
#include <cmath>

namespace WardExpression
{
inline double Limit(double value, double low, double high)
{
    if (!std::isfinite(value)) return 0.;
    return value < low ? low : value > high ? high : value;
}

inline double Approach(double old, double target, double rate, double dt)
{
    return target + (old - target)*std::exp(-rate*dt);
}

// 呼吸の周期は歩行や疲労で緩やかに変わる。腕と顎が同じ位相を参照する。
struct Breathing
{
    double Phase = 0.;
    void Advance(double dt, double movement, double fatigue)
    {
        const double rate = 1.58 + .56*Limit(movement,0.,1.) + .36*Limit(fatigue,0.,1.);
        Phase = std::fmod(Phase + Limit(dt,0.,.2)*rate, 6.283185307179586);
    }
    double Sample(double offset) const
    {
        const double t = Phase + offset;
        return std::sin(t + .12*std::sin(t));
    }
    double Arm(double offset, double movement, bool busy, bool reduced) const
    {
        return busy || reduced ? 0. : (1.-Limit(movement,0.,1.))*Sample(offset);
    }
};

struct Focus
{
    double Eyes = 0., Head = 0., Effort = 0., Turn = 0.;
    double LastYaw = 0.;
    bool Ready = false;

    void Step(double dt, double target, double yaw, double effort, bool reduced)
    {
        // リスポーンや時間の巻き戻りでは以前の相手の方向を引きずらない。
        if (!std::isfinite(dt) || dt > .25 || dt < 0. || !std::isfinite(yaw))
        {
            *this = Focus{};
            return;
        }
        const double delta = Ready ? std::remainder(yaw - LastYaw, 360.) : 0.;
        LastYaw = yaw;
        Ready = true;
        effort = Limit(effort,0.,1.);
        Effort = Approach(Effort, effort, effort > Effort ? 16. : 5., dt);
        if (reduced)
        {
            Eyes = Head = Turn = 0.;
            return;
        }
        // 真後ろにいる標的を追い続けると ±180°の境界で顔が反転するので、
        // 側面に来たところから滑らかに正面へ戻す。視線が先に動き、首が追従。
        const double side = Limit((110.-std::abs(target))/35.,0.,1.);
        const double aim = Limit(target,-55.,55.)*side;
        Eyes = Approach(Eyes,.11*aim,18.,dt);
        Head = Approach(Head,.21*aim,7.,dt);
        // 遠距離の顔更新でも同じ角速度に同じ遅れを設定する。
        if (dt > 0.) Turn = Approach(Turn, Limit(-.025*delta/dt,-4.,4.), 10., dt);
    }
};

struct Expression
{
    double Brow, Squint, Jaw, Smile, Pitch, Yaw, Roll, EyeYaw, EyePitch;
};

inline Expression Sample(const Focus &focus, double phase, double breath, double hurt,
                         double blink, double fatigue, int result, bool reduced)
{
    const double amplitude = reduced ? 0. : 1.;
    const double t = focus.Effort;
    const double recoil = Limit(hurt,0.,1.);
    const double surprise = 4.*recoil*(1.-recoil);
    const double flinch = recoil*recoil*recoil;
    const double neutral = (1.-t)*(1.-recoil);
    const double restSmile = .055*std::sin(phase*.91)*neutral;
    // ぶつかった瞬間は目を閉じ、驚きから待機表情へと戻す。
    const double squeeze = .09*fatigue + .18*t + .92*flinch;
    return {
        Limit(.075*std::sin(phase*1.17)*neutral - .10*fatigue - .45*t - .56*flinch
              + .39*surprise, -1.,1.),
        Limit(blink > squeeze ? blink : squeeze, 0.,1.),
        Limit(.045 + (.5+.5*breath)*(.075+.12*fatigue) + .21*t + .52*recoil
              + .24*surprise, 0.,1.),
        result ? (result>0 ? 1. : -.6) : Limit(restSmile-.22*t-.78*recoil,-1.,1.),
        amplitude*Limit(.75*breath + .32*std::sin(phase*1.8) - 1.6*t + 8.*recoil, -5.,10.),
        amplitude*Limit(focus.Head + focus.Turn + 1.9*std::sin(phase*.95)*neutral,-16.,16.),
        amplitude*Limit(.9*std::cos(phase*1.13)*neutral + 4.6*recoil, -2.,6.),
        amplitude*Limit(focus.Eyes + 1.2*std::sin(phase*1.26)*neutral, -7.,7.),
        amplitude*Limit(.62*std::sin(phase*1.6) + .4*surprise, -1.1,1.1)
    };
}
}
