#pragma once
#include "WardBodyData.h"

// Scan0～2 の写真と同じ画素座標。頂点位置やUVは動かさず、陰影と法線のみに適用する。
namespace WardClothing
{
struct Finish
{
    double Shade = 0.;
    double Tilt = 0.;
};

inline double Bell(double delta, double radius)
{
    return 1. - WardBody::Smooth(0., radius, std::abs(delta));
}

// 折り山の上と下で面の向きを反転し、下側だけにごく弱い影を残す。
inline void Ridge(Finish &finish, double distance, double width, double weight)
{
    if (std::abs(distance) >= width * 1.5) return;
    const double above = Bell(distance + width * .5, width);
    const double below = Bell(distance - width * .5, width);
    finish.Tilt += weight * (above - below);
    finish.Shade += weight * .42 * below;
}

struct Button
{
    int Job;
    double U, Row;
};

// 写真にある留め具の中心。スクラブと背中には追加しない。
constexpr Button Buttons[] = {{0,351,298}, {0,351,370}, {0,351,443}, {0,351,515},
                              {2,287,412}, {2,282,490}, {2,275,577}};

inline Finish Fastener(int job, bool back, double u, double row)
{
    Finish result;
    if (back || job == 1) return result;
    for (const auto &button : Buttons)
    {
        if (button.Job == job && std::abs(row - button.Row) < 10.)
            Ridge(result, row - button.Row, 6.5, .14 * Bell(u - button.U, 13.));
    }
    return result;
}

inline Finish Torso(int job, bool back, double u, double row, double across)
{
    using WardBody::Smooth;
    const double side = std::abs(across);
    const double hem = job == 0 ? 640. : job == 1 ? 600. : 738.;
    if (side >= 1. || row <= 280. || row > hem + 10.) return {};
    // 肩から上、後ろ身頃との接合部、白衣の開き（ネクタイ・ベルト）を避ける。
    double cloth = Smooth(280., 295., row) * (1. - Smooth(.78, 1., side));
    if (job == 2 && !back)
        cloth *= Smooth(26., 43., std::abs(u - 326.));
    Finish detail;
    if (job == 0)
    {
        // ストライプは写真を利用し、織り地の方向に沿う低周波の明暗のみを足す。
        detail.Shade = .016 + .009 * std::sin(u * .136 + .65 * std::sin(row * .032));
        if (!back) detail.Shade += .046 * Bell(u - 340., 10.);
    }
    if (job == 2 && back)
        detail.Shade += .044 * Bell(u - 925., 13.);
    // 腰に向かって細くなる2本の折り目と、折り返した裾の縫い目。
    const double folds = (back ? .072 : .052) * Smooth(.10, .54, side);
    Ridge(detail, row - (432. + 37. * side - 12. * across), 15., folds);
    Ridge(detail, row - (488. - 23. * side + 8. * across), 11., folds * .7);
    Ridge(detail, row - hem, 6., .078);
    const auto button = Fastener(job, back, u, row);
    return {detail.Shade * cloth + button.Shade, detail.Tilt * cloth + button.Tilt};
}

inline Finish Shoe(int job, bool back, double row, double across)
{
    using WardBody::Smooth;
    if (row <= 1170.) return {};
    // 最下段は職種ごとに1224/1225行。周囲と底面中央を同じゴム色にする。
    const double tread = Smooth(1217., 1224., row);
    const double rim = Bell(row - 1215., 5.);
    const double center = 1. - across * across;
    const double upper = Smooth(1170., 1187., row) * (1. - Smooth(1207., 1217., row));
    Finish detail;
    detail.Shade = (job == 2 ? .22 : .155) * tread + .072 * rim;
    detail.Shade += upper * (.038 - .029 * center);
    if (!back)
    {
        // 甲の曲がりとつま先の丸み。スリッパ、運動靴、革靴で反射の幅を変える。
        const double width = job == 0 ? 12. : job == 1 ? 7. : 9.;
        Ridge(detail, row - 1192. - 7. * center, width, .065 * center);
        detail.Tilt += (job == 2 ? .13 : .085) * Bell(row - 1207., 12.) * center;
    }
    return detail;
}
}
