// ゲームと同じ断面・投影UVで、写真の留め具に陰影が届き、接合部には届かないことを確認。
#include "../Source/Ward/WardClothing.h"
#include "../Source/Ward/Profiles.inl"
#include <cassert>
#include <cmath>
#include <iostream>

static bool Blank(WardClothing::Finish value)
{
    return value.Shade == 0. && value.Tilt == 0.;
}

static void Bounds(WardClothing::Finish value)
{
    assert(std::isfinite(value.Shade) && std::isfinite(value.Tilt));
    assert(value.Shade >= 0. && value.Shade <= .225);
    assert(std::abs(value.Tilt) < .20);
}

int main()
{
    using namespace WardClothing;
    constexpr double pi = 3.141592653589793;
    int hits[7]{}, cloth[3]{}, wrinkles[3]{}, hems[3]{}, soles[3]{}, uppers[3]{};
    for (const auto &r : Anatomy)
    {
        const int job = r[0], section = r[1], y = r[2];
        if (section == 1 || section == 2) continue;
        for (int back = 0; back <= 1; ++back)
        {
            const int lo = r[3 + back * 2], hi = r[4 + back * 2];
            const double edge = std::fmin(6., (hi - lo) * .32);
            const int cols = section == 0 ? 25 : 18;
            for (int i = 0; i <= cols; ++i)
            {
                const double across = 2. * i / cols - 1.;
                const double side = std::sin(pi * (.5 * across + back));
                const double u = (hi + lo) * .5 + (back ? side : -side) * ((hi - lo) * .5 - edge);
                if (section == 0)
                {
                    const auto detail = Torso(job, back, u, y, across);
                    Bounds(detail);
                    if (y <= 280 || i == 0 || i == cols) assert(Blank(detail));
                    if (y > 300 && y < 400 && detail.Shade > .005) ++cloth[job];
                    if (y > 420 && y < 500 && std::abs(detail.Tilt) > .02 && back) ++wrinkles[job];
                    if (y > 590 && std::abs(detail.Tilt) > .02) ++hems[job];
                    const auto button = Fastener(job, back, u, y);
                    if (back || job == 1) assert(Blank(button));
                    if (std::abs(button.Tilt) <= .03) continue;
                    int anchors = 0;
                    for (int k = 0; k < 7; ++k)
                    {
                        const auto &b = Buttons[k];
                        if (b.Job == job && std::abs(y-b.Row) < 10. && std::abs(u-b.U) < 13.)
                        {
                            ++hits[k];
                            ++anchors;
                        }
                    }
                    assert(anchors == 1);
                }
                else
                {
                    const auto shoe = Shoe(job, back, y, across);
                    Bounds(shoe);
                    if (y <= 1170) assert(Blank(shoe));
                    if (i == 0 || i == cols)
                    {
                        const auto other = Shoe(job, !back, y, -across);
                        assert(shoe.Shade == other.Shade && shoe.Tilt == other.Tilt);
                    }
                    if (y >= 1224)
                    {
                        const auto center = Shoe(job, back, y, 1.);
                        assert(shoe.Shade > .15 && shoe.Shade == center.Shade && shoe.Tilt == 0.);
                        ++soles[job];
                    }
                    if (y > 1180 && y < 1215 && shoe.Tilt > .03) ++uppers[job];
                }
            }
        }
    }
    for (int count : hits) assert(count > 0);
    for (int job = 0; job < 3; ++job)
    {
        assert(wrinkles[job] && hems[job] && uppers[job] && soles[job] == 2*2*19);
        assert(Blank(Torso(job, false, 351., 200., 0.)));
    }
    assert(cloth[0] > 100);
    std::cout << "Three uniforms, seven photo buttons and twelve shoe halves checked.\n";
}
