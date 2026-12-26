#pragma once

namespace WardApparel
{
// Profiles.inl の左右の断面中心を関節位置の行に沿って線形補間した値。
// 軸の高さ、ユーザー設定、コリジョン、胴体・首のスケールは変えない。
// 医師の腰は白衣が覆い、脚の断面が719行からしかないので従来値を保持する。
struct Anchors
{
    double Shoulder, Elbow, Wrist, Hip, Knee;
};
constexpr Anchors Limb[3][2]={
    {{116.1,158.9,214.0,64.5,78.5},{-118.6,-159.4,-208.5,-63.6,-76.5}},
    {{115.1,147.9,196.9,66.5,76.7},{-114.1,-148.1,-193.5,-65.5,-68.1}},
    {{131.1,175.9,226.6,62.0,79.1},{-130.2,-172.7,-226.5,-62.0,-77.6}}
};

// 靴の断面は床の6〜7行手前で終わる。原画から残りの靴底の帯を2段使う。
// y はテクスチャ行、残りは原画での表裏それぞれの端。端の色移りを防ぐ余白は別途設定。
struct SoleBand {int Y, FrontLeft, FrontRight, BackLeft, BackRight;};
constexpr int LastRow[]={1225,1224,1224};
constexpr SoleBand Sole[3][2][2]={
    {{{1228,202,271,954,1013},{1232,205,267,957,1009}},
     {{1228,393,462,781,840},{1232,396,459,785,838}}},
    {{{1229,209,274,961,1023},{1236,212,272,962,1018}},
     {{1229,390,456,793,852},{1236,394,453,796,852}}},
    {{{1227,198,263,980,1035},{1236,199,262,981,1031}},
     {{1227,394,459,812,865},{1236,397,457,815,864}}}
};
constexpr double SoleZ(int ring){return ring==0?3.:0.;}
constexpr double Inset(int job,int foot,int ring,bool back,bool right)
{
    // 医師の靴は、後ろ側の輪郭が 1224..1229 行で左右とも急に細くなる。
    return back && job==2 && !ring && (foot==0?right:!right) ? 10. : 6.;
}
constexpr int LimbColumns=18;
constexpr int SoleVertices=20*(LimbColumns+1);
// 遊脚が浮くフレームは残す。接地面より下のときだけ描画ルートを引き上げる。
constexpr double FloorLimit(double intendedHeight,double lowestFoot)
{
    return intendedHeight+lowestFoot<0. ? -lowestFoot : intendedHeight;
}
}
