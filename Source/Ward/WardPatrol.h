#pragma once
#include <cmath>

namespace WardPatrol
{
constexpr double WarningSeconds = 1.;
constexpr double QuietSeconds = .8;
constexpr double Duration = WarningSeconds + QuietSeconds;

// 院長巡回は1試合1回。試合の乱数列・時計・得点には触れない。
class State
{
    enum class Phase { Pending, Running, Done };
    Phase Status = Phase::Pending;
    double Played = 0., Age = 0.;

  public:
    void Reset() { *this = State{}; }
    bool Active() const { return Status == Phase::Running; }
    bool Warning() const { return Active() && Age < WarningSeconds; }
    bool Quiet() const { return Active() && Age >= WarningSeconds; }
    double Elapsed() const { return Active() ? Age : -1.; }
    double Remaining() const { return Active() ? (Warning() ? WarningSeconds : Duration) - Age : 0.; }

    // left はこのフレーム開始時の残り時間。練習中と一時停止中は発動時計を進めない。
    void Advance(double dt, double left, bool practice, int callState, bool paused = false, int leadingScore = 0)
    {
        if (paused || Status == Phase::Done) return;
        if (practice || callState)
        {
            // 発動済みの演出を中断しても、再開時の二重発動はさせない。
            if (Active()) Status = Phase::Done;
            if (practice || Status == Phase::Done) return;
        }
        if (!std::isfinite(dt) || !std::isfinite(left) || dt <= 0.) return;
        if (left <= dt)
        {
            Status = Phase::Done;
            return;
        }
        constexpr double Tolerance = 1.e-6;
        if (Status == Phase::Pending)
        {
            // 早く決着する試合でも、最初の5秒は移動と投球を覚える時間として残す。
            const double trigger = leadingScore >= 2 ? 5. : 10.;
            const double delay = Played < trigger ? trigger - Played : 0.;
            Played += dt;
            // 密会中に発動時刻を過ぎても、空き時間に入るまで予告は消費しない。
            if (callState || dt + Tolerance < delay) return;
            if (left - delay <= Duration)
            {
                Status = Phase::Done;
                return;
            }
            Status = Phase::Running;
            dt = dt > delay ? dt - delay : 0.;
        }
        Age += dt;
        if (Age + Tolerance >= Duration) Status = Phase::Done;
        else if (Age < WarningSeconds && Age + Tolerance >= WarningSeconds) Age = WarningSeconds;
    }
};

// 静止の瞬間だけ手を後ろに回す。反応のずれは固定し、再戦で同じ動きにする。
inline double PoseWeight(double elapsed, int index, bool reduced)
{
    if (!std::isfinite(elapsed) || elapsed <= WarningSeconds || elapsed >= Duration) return 0.;
    auto smooth = [](double x)
    {
        if (x <= 0.) return 0.;
        if (x >= 1.) return 1.;
        return x * x * (3. - 2. * x);
    };
    const double lag = reduced ? 0. : .025 * ((index * 5) % 6);
    const double ease = reduced ? .28 : .16;
    return smooth((elapsed - WarningSeconds - lag) / ease) * smooth((Duration - elapsed) / ease);
}
}
