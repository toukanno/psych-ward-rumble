#include "../Source/Ward/WardPatrol.h"
#include <cassert>
#include <iostream>
#include <limits>

using WardPatrol::State;
static bool Near(double a, double b) { return std::abs(a - b) < 2.e-6; }

static void CheckRate(int fps)
{
    State patrol;
    const float dt = 1.f / fps;
    int warnings = 0, quiet = 0;
    for (int i = 0; i < 30 * fps; ++i)
    {
        patrol.Advance(dt, 90. - i * double(dt), false, 0);
        assert(patrol.Active() == (patrol.Warning() || patrol.Quiet()));
        if (patrol.Warning()) ++warnings;
        if (patrol.Quiet()) ++quiet;
        if (i + 1 == 10 * fps) assert(patrol.Warning() && Near(patrol.Remaining(), 1.));
        if (i + 1 == 11 * fps) assert(patrol.Quiet() && Near(patrol.Remaining(), .8));
    }
    assert(warnings == fps && quiet == fps * 4 / 5);
    assert(!patrol.Active() && patrol.Elapsed() < 0. && patrol.Remaining() == 0.);
}

int main()
{
    for (int hz : {20, 30, 60, 120}) CheckRate(hz);

    // 練習で経過した時間、ポーズ、無効な時間は発動条件に含めない。
    State p;
    p.Advance(90., 90., true, 0);
    p.Advance(15., 90., false, 0, true);
    p.Advance(std::numeric_limits<double>::infinity(), 90., false, 0);
    p.Advance(15., std::numeric_limits<double>::quiet_NaN(), false, 0);
    p.Advance(-2., 90., false, 0);
    p.Advance(4.9, 90., false, 0, false, 2);
    assert(!p.Active());
    p.Advance(.2, 85.1, false, 0, false, 2);
    assert(p.Warning() && Near(p.Elapsed(), .1));
    p.Advance(5., 84.9, false, 0, true);
    assert(p.Warning() && Near(p.Elapsed(), .1));
    p.Advance(.95, 84.9, false, 0);
    assert(p.Quiet() && Near(p.Remaining(), .75));
    p.Advance(.1, 83.95, true, 0);
    p.Advance(.1, 83.95, false, 0);
    p.Advance(10., 83.85, false, 0);
    assert(!p.Active());

    // 病室への移動、カーテンが閉じている間は保留。終了後に全長の予告を行う。
    p.Reset();
    p.Advance(7., 90., false, 0);
    p.Advance(3.1, 83., false, 1);
    assert(!p.Active());
    p.Advance(7., 79.9, false, 2);
    assert(!p.Active());
    p.Advance(.05, 72.9, false, 0);
    assert(p.Warning() && Near(p.Remaining(), .95));
    p.Advance(.1, 72.85, false, 1);
    assert(!p.Active());
    p.Advance(.1, 72.75, false, 0);
    assert(!p.Active());

    // 長いフレームで予告も静止も通過した場合、後から静止時間を付け足さない。
    p.Reset();
    p.Advance(11.4, 90., false, 0);
    assert(p.Quiet() && Near(p.Remaining(), .4));
    p.Advance(8., 78.6, false, 0);
    assert(!p.Active());
    p.Reset();
    p.Advance(12., 90., false, 0);
    p.Advance(.05, 78., false, 0);
    assert(!p.Active());
    p.Reset();
    p.Advance(10., 11.7, false, 0);
    assert(!p.Active());
    p.Reset();
    p.Advance(10., 90., false, 0);
    p.Advance(.1, .1, false, 0);
    assert(!p.Active());

    // 演出中だけ両手を下げ、終了直前には通常モーションへ戻る。動き軽減時は同期。
    using WardPatrol::PoseWeight;
    for (int i = 0; i < 6; ++i)
    {
        for (bool reduced : {false, true})
        {
            assert(PoseWeight(1., i, reduced) == 0.);
            assert(PoseWeight(1.4, i, reduced) == 1.);
            assert(PoseWeight(1.8, i, reduced) == 0.);
            double previous = 0.;
            for (int step = 0; step <= 800; ++step)
            {
                const double age = 1. + step * .001;
                const double weight = PoseWeight(age, i, reduced);
                assert(weight >= 0. && weight <= 1.);
                assert(std::abs(weight - previous) < .01);
                if (reduced) assert(weight == PoseWeight(age, 0, true));
                previous = weight;
            }
        }
    }
    std::cout << "Patrol timing, interruptions, match reset and pose weights OK\n";
}
