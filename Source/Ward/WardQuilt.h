#pragma once
#include <algorithm>
#include <cmath>

namespace WardQuilt
{
constexpr double Window = .35;
constexpr double Cooldown = 2.;
constexpr double Linger = .12;

struct Guard
{
    double Remaining = 0.;
    double Cooldown = 0.;
    double Impact = 0.;
    double Yaw = 0.;

    bool Active() const { return Remaining > 0.; }
    bool Visible() const { return Active() || Impact > 0.; }

    bool Start(int job, double worldYaw)
    {
        if ((job != 1 && job != 2) || Cooldown > 0. || !std::isfinite(worldYaw))
            return false;
        Remaining = Window;
        Cooldown = WardQuilt::Cooldown;
        Yaw = worldYaw;
        return true;
    }

    bool Reflect(int shooterJob, bool reflected, bool special, double incomingYaw)
    {
        // 通常の枕を一つだけ返す。反射の演出中は二つ目を防げない。
        if (!Active() || shooterJob != 0 || reflected || special || !std::isfinite(incomingYaw))
            return false;
        Remaining = 0.;
        Impact = Linger;
        Yaw = incomingYaw;
        return true;
    }

    void Cancel()
    {
        // ダウンで中断しても、次に使える時刻は早めない。
        Remaining = Impact = 0.;
    }

    void Tick(double dt)
    {
        if (!std::isfinite(dt) || dt <= 0. || Cooldown <= 0.)
            return;
        // float のフレーム時間を積算しても終了が 1 フレーム遅れないようにする。
        auto advance = [dt](double seconds) { return seconds > dt + 1.e-7 ? seconds - dt : 0.; };
        Remaining = advance(Remaining);
        Impact = advance(Impact);
        Cooldown = advance(Cooldown);
    }
};

struct Pose
{
    double Reach, Height, WidthScale, HeightScale, Pitch;
};

inline Pose Fabric(const Guard &guard)
{
    auto ease = [](double t)
    {
        t = std::clamp(t, 0., 1.);
        return t*t*(3. - 2.*t);
    };
    // 一度胸元で受け、腕を伸ばす方向へ押し返す。最後だけ裾をたたむ。
    const double spread = guard.Impact > 0. ? ease(guard.Impact / .045)
        : ease((Window - guard.Remaining) / .065) * ease(guard.Remaining / .065);
    const double push = guard.Impact > 0. ? std::sin(3.141592653589793 * guard.Impact / Linger) : 0.;
    return {32. + 14.*spread + 9.*push, 86. + 16.*spread + 4.*push,
            .42 + .58*spread, .26 + .74*spread, -22. + 25.*spread + 9.*push};
}
}
