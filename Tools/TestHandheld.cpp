#include "../Source/Ward/WardHandheld.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

using WardHandheld::Meter;

static bool Near(double Actual, double Expected)
{
    return std::abs(Actual - Expected) < .0001;
}

int main()
{
    // 斜め移動と視点変更ではデッドゾーンの扱いが異なる。
    using WardHandheld::StickActive;
    assert(!StickActive(.2, 0., 1., 1., false, .2));
    assert(StickActive(.15, .15, 0., 0., false, .2));
    assert(!StickActive(0., 0., .15, .15, true, .2));
    assert(StickActive(0., 0., -.21, 0., true, .2));
    assert(StickActive(0., 0., 0., .3, true, .2));

    // 実時間とゲーム側の時間刻みを区別し、低速フレームもそのまま数える。
    for (int Rate : {10, 30, 60, 120})
    {
        Meter Sample;
        for (int I = 0; I < Rate / 2; ++I)
            Sample.Step(1, 16777216. + double(I) / Rate);
        assert(!Sample.HasRecent());
        Sample.Step(1, 16777216.5);
        assert(Sample.HasRecent());
        assert(Near(Sample.RecentFPS(), Rate));
        assert(Near(Sample.RecentMs(), 1000. / Rate));
        assert(Sample.FrameCount() == Rate / 2);
    }

    Meter Round;
    Round.Step(0, 0.);
    Round.Step(1, 2.);
    assert(Round.FrameCount() == 0 && Round.RoundFPS() == 0.);
    for (int I = 1; I <= 50; ++I)
        Round.Step(1, 2. + I * .01);
    assert(Near(Round.RecentFPS(), 100.));
    Round.Step(3, 2.51);
    Round.Step(3, 15.);
    Round.Step(1, 16.);
    assert(!Round.HasRecent() && Round.FrameCount() == 50);
    for (int I = 1; I <= 49; ++I)
        Round.Step(1, 16. + I * .02);
    assert(!Round.HasP99() && Round.P99Ms() == 0. && !Round.P99Clipped());
    Round.Step(1, 17.);
    assert(Near(Round.RecentMs(), 20.) && Near(Round.RecentFPS(), 50.));
    Round.Step(2, 17.1);
    Round.Step(2, 22.);
    assert(Round.HasP99() && Round.FrameCount() == 100);
    assert(Near(Round.RoundFPS(), 100. / 1.5));
    assert(Round.P99Ms() == 20. && !Round.P99Clipped());
    Round.Step(1, 23.);
    assert(Round.FrameCount() == 0 && !Round.HasRecent() && !Round.HasP99());
    Round.Step(1, 23.25);
    Round.Step(0, 24.);
    assert(Round.FrameCount() == 0 && Round.RoundFPS() == 0.);

    // 100個のうち最も遅い1個だけならP99には入らず、2個目で上限を超える。
    Meter Tail;
    for (int I = 0; I <= 99; ++I)
        Tail.Step(1, I / 60.);
    Tail.Step(1, 3.);
    assert(Tail.P99Ms() == 17. && !Tail.P99Clipped());
    Tail.Step(1, 4.);
    assert(Tail.P99Ms() == 1000. && !Tail.P99Clipped());
    Tail.Step(1, 6.);
    assert(Tail.P99Ms() == 1000. && Tail.P99Clipped());

    Meter Clock;
    for (double Time : {2., 2., 1., 1.0000001, -1., std::numeric_limits<double>::infinity(),
                        std::numeric_limits<double>::quiet_NaN(), 8., 108.})
        Clock.Step(1, Time);
    assert(Clock.FrameCount() == 0 && Clock.RecentFPS() == 0.);
    Clock.Step(1, 108.125);
    assert(Clock.FrameCount() == 1 && Near(Clock.RoundFPS(), 8.));
    std::cout << "Handheld frame timing, pause, replay and P99 checks passed\n";
}
