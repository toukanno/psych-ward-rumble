#include "../Source/Ward/WardQuilt.h"
#include <cassert>
#include <limits>

int main()
{
    using namespace WardQuilt;
    Guard guard;
    const double invalid = std::numeric_limits<double>::quiet_NaN();
    assert(!guard.Visible() && !guard.Reflect(0, false, false, 0.));
    for (int job : {-1, 0, 3})
        assert(!guard.Start(job, 10.));
    assert(!guard.Start(1, invalid));

    for (int job : {1, 2})
    {
        assert(guard.Start(job, -45.));
        assert(guard.Active() && guard.Visible());
        guard.Tick(-1.);
        guard.Tick(invalid);
        assert(guard.Cooldown == Cooldown && guard.Remaining == Window);
        const auto opening = Fabric(guard);
        guard.Tick(.1);
        assert(!guard.Start(job, 90.) && guard.Yaw == -45.);
        const auto opened = Fabric(guard);
        assert(opened.WidthScale > opening.WidthScale && opened.Height > opening.Height);
        // 非対象の弾が先に来ても、枕を返す権利を消費しない。
        for (int other : {-1, 1, 2})
            assert(!guard.Reflect(other, false, false, 0.));
        assert(!guard.Reflect(0, true, false, 0.));
        assert(!guard.Reflect(0, false, true, 0.));
        assert(!guard.Reflect(0, false, false, invalid));
        guard.Tick(Window - .101);
        assert(guard.Reflect(0, false, false, 135.));
        assert(!guard.Reflect(0, false, false, 15.));
        assert(!guard.Active() && guard.Visible() && guard.Yaw == 135.);
        guard.Tick(Linger / 2.);
        assert(Fabric(guard).Reach > opened.Reach);
        guard.Tick(Linger / 2.);
        assert(!guard.Visible() && !guard.Start(job, 0.));
        guard.Tick(Cooldown - Window + .001 - Linger);
        assert(guard.Cooldown == 0.);
    }

    // 60 Hz、120 Hz の境界で受付終了と再使用可能時刻を検査する。
    for (int hz : {60, 120})
    {
        assert(guard.Start(1, 0.));
        for (int i = 0; i < 2 * hz; ++i)
        {
            assert(guard.Active() == (i < hz * 35 / 100));
            assert(!guard.Start(1, 0.));
            guard.Tick(1.f / hz);
        }
        assert(guard.Cooldown == 0.);
    }
    assert(guard.Start(2, 0.));
    guard.Tick(Window);
    assert(!guard.Reflect(0, false, false, 90.));
    guard.Tick(5.);
    assert(guard.Start(2, 0.));
    guard.Cancel();
    assert(!guard.Visible() && !guard.Active() && guard.Cooldown == Cooldown);
    assert(!guard.Start(2, 0.));
}
