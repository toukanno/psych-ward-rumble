#include "../Source/Ward/WardExpression.h"
#include <cassert>
#include <initializer_list>
#include <limits>

using namespace WardExpression;

static void Same(double a, double b)
{
    assert(std::abs(a - b) < 1.e-10);
}

int main()
{
    // 描画頻度を落としても、1秒間同じ相手を見つつ回転した結果が変わらない。
    for (int fps : {10, 15, 30, 60, 120})
    {
        Focus f;
        Breathing rest, moving;
        f.Step(0., 0., 0., 0., false);
        for (int i = 1; i <= fps; ++i)
        {
            f.Step(1./fps, 50., 60.*i/fps, 1., false);
            moving.Advance(1./fps, 1., 1.);
            rest.Advance(1./fps, 0., 0.);
        }
        Same(f.Eyes, 5.5*(1.-std::exp(-18.)));
        Same(f.Head, 10.5*(1.-std::exp(-7.)));
        Same(f.Turn, -1.5*(1.-std::exp(-10.)));
        Same(f.Effort, 1.-std::exp(-16.));
        Same(rest.Phase, 1.58);
        Same(moving.Phase, 2.5);
        assert(rest.Sample(0.) != rest.Sample(.827));
        Same(rest.Arm(.5, 0., false, false), rest.Sample(.5));
        Same(rest.Arm(.5, .6, false, false), .4*rest.Sample(.5));
        Same(rest.Arm(.5, 1., false, false), 0.);
        Same(rest.Arm(.5, 0., true, false), 0.);
        Same(rest.Arm(.5, 0., false, true), 0.);
    }

    // ±180度の通過は短い経路を通る。目が首に先行し、背後の相手には正面へ戻る。
    Focus f;
    f.Step(.05, 40., 179., 1., false);
    assert(f.Eyes/4.4 > f.Head/8.4);
    assert(f.Effort > .5 && f.Effort < 1.);
    f.Step(.05, 40., -179., 1., false);
    assert(f.Turn < 0. && f.Turn > -1.);
    const auto tense = Sample(f, 0., 0., 0., 0., 0., 0, false);
    f.Step(.05, 180., -179., 0., false);
    assert(f.Effort > .5 && f.Eyes > 0. && f.Head > 0.);
    for (int i = 0; i < 30; ++i)
        f.Step(.05, i%2 ? -179. : 179., -179., 0., false);
    assert(f.Eyes < .001 && f.Head < .001 && f.Effort < .001 && std::abs(f.Turn) < .001);
    const auto rest = Sample(f, 0., 0., 0., 0., 0., 0, false);
    assert(tense.Brow < rest.Brow && tense.Squint > rest.Squint && tense.Jaw > rest.Jaw);
    const auto flinch = Sample(f, 0., 0., 1., 0., 0., 0, false);
    const auto surprise = Sample(f, 0., 0., .5, 0., 0., 0, false);
    assert(flinch.Squint > .9 && surprise.Squint < .2);
    assert(flinch.Brow < rest.Brow && surprise.Brow > rest.Brow && surprise.Jaw > rest.Jaw);
    assert(Sample(f, 0., 0., .5, 1., 0., 0, false).Squint == 1.);
    assert(Sample(f, 0., 1., 0., 0., 1., 0, false).Jaw > rest.Jaw);
    Same(Sample(f, 0., 0., 0., 0., 0., 1, false).Smile, 1.);
    Same(Sample(f, 0., 0., 0., 0., 0., -1, false).Smile, -.6);
    assert(std::abs(rest.Smile) < .001);

    // 瞬間回転、フレーム欠落、揺れ軽減を含む長時間の可動域検査。
    Breathing breath;
    for (int i = 0; i < 40000; ++i)
    {
        const double dt = i%3 ? .033 : .1;
        const double t = i*.017, recoil = (i%23)/22., fatigue = (i%51)/50.;
        const bool reduced = i%67 == 0;
        breath.Advance(dt, std::sin(t), fatigue);
        const double b = breath.Sample(.217);
        assert(std::abs(b) <= 1. && breath.Phase >= 0. && breath.Phase < 6.284);
        f.Step(dt, 180.*std::sin(t), std::remainder(i*11., 360.), std::cos(t), reduced);
        const auto p = Sample(f, t, b, recoil, std::sin(t), fatigue, 0, reduced);
        assert(std::abs(p.Brow) <= 1. && std::abs(p.Smile) <= 1.);
        assert(p.Squint >= 0. && p.Squint <= 1. && p.Jaw >= 0. && p.Jaw <= 1.);
        assert(p.Pitch >= -5. && p.Pitch <= 10. && p.Roll >= -2. && p.Roll <= 6.);
        assert(std::abs(p.Yaw) <= 16. && std::abs(p.EyeYaw) <= 7. && std::abs(p.EyePitch) <= 1.1);
        if (reduced)
        {
            assert(p.Pitch == 0. && p.Roll == 0. && p.Yaw == 0. && p.EyeYaw == 0. && p.EyePitch == 0.);
            assert(f.Head == 0. && f.Eyes == 0. && f.Turn == 0.);
        }
    }
    for (double gap : {-.05, .26, std::numeric_limits<double>::quiet_NaN()})
    {
        f.Step(.05, 60., 40., 1., false);
        assert(f.Head > 0. && f.Effort > 0.);
        f.Step(gap, 60., 40., 1., false);
        assert(!f.Ready && f.Head == 0. && f.Eyes == 0. && f.Effort == 0. && f.Turn == 0.);
    }
}
