#pragma once

namespace WardScan
{
struct FPad
{
    double Left, Right;
};

// 原画のマゼンタ境界が急に曲がる部分のみ、通常のパディング後にUVを内側へ寄せる。
// 形状、法線、リグと首の接合リングはそのまま。数値の単位は原画のピクセル。
// Tools/ScanAudit.py は同じ表と実PNGを読み、隣接行の線形補間も検査する。
struct FRow
{
    int Job, Section, Y, Back, Left, Right;
};
constexpr FRow Pads[]={
    {0,0,24,0,1,0},
    {0,0,26,0,2,0},
    {0,1,395,0,0,13},
    {0,1,400,0,0,2},
    {0,1,395,1,2,0},
    {0,1,400,1,3,0},
    {0,2,400,1,0,1},
    {0,2,405,1,0,4},
    {0,2,610,1,1,0},
    {0,2,615,1,1,0},
    {0,3,1165,0,1,1},
    {0,3,1170,0,0,1},
    {1,1,370,0,0,6},
    {1,1,375,0,0,4},
    {1,1,370,1,2,0},
    {1,1,375,1,2,0},
    {1,2,375,1,0,14},
    {1,2,380,1,0,2},
    {2,0,148,1,0,1},
    {2,1,690,0,0,1},
    {2,1,400,1,6,0},
    {2,1,405,1,4,0},
    {2,3,759,1,4,0},
    {2,3,764,1,2,0},
    {2,4,759,1,0,1},
};

constexpr FPad Inset(int Job,int Section,int Row,bool Back)
{
    for(const auto &P:Pads)
        if(P.Job==Job && P.Section==Section && P.Y==Row && P.Back==int(Back))
            return {double(P.Left),double(P.Right)};
    return {0.,0.};
}
}
