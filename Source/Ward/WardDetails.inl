// FWardSurface 定義の直後に読み込む。手足は既存の描画セクションに収める。
#include "WardDetailsData.h"
#include "WardClothing.h"

void WardDetailProfile(int Section, double Y, double &Width, double &Depth)
{
    WardDetail::Profile(Section, Y, Width, Depth);
}

void WardFinishDetails(FWardSurface &Surface, int Section, int Back, int Cols, double Scale, V Pivot, int Job)
{
    if (Cols < 2 || Scale <= 0.) return;
    const int Ring = Cols + 1;
    auto Shade = [&](int Index, const WardClothing::Finish &Detail)
    {
        auto &Tint = Surface.Tint[Index];
        const float Gain = float(1. - Detail.Shade);
        Tint.R *= Gain;
        Tint.G *= Gain;
        Tint.B *= Gain;
        if (Detail.Tilt != 0.)
        {
            auto &Normal = Surface.Normals[Index];
            Normal.Z += Detail.Tilt;
            Normal = Normal.GetSafeNormal();
        }
    };
    if (!Section)
    {
        // 胴体は首の有無でキャップ数が異なる。完全な断面だけを走査し首の色を保持。
        for (int Row = 0; Row + Ring <= Surface.Vertices.Num(); Row += Ring)
        {
            const double Y = Surface.UV[Row].Y * 1254. - .5;
            if (Y <= 280.) continue;
            for (int Col = 1; Col < Cols; ++Col)
                Shade(Row + Col, WardClothing::Torso(Job, Back != 0, Surface.UV[Row + Col].X * 1254.,
                                                     Y, 2. * Col / Cols - 1.));
        }
        return;
    }
    Surface.Tint.Init(FLinearColor::White, Surface.Vertices.Num());
    // 先端・基部のキャップ中心2頂点を除いた、元の断面だけを扱う。
    const int Last = Surface.Vertices.Num() - 2 - Ring;
    if (Section >= 3)
    {
        for (int Row = 0; Row <= Last; Row += Ring)
        {
            const double ScanY = Surface.UV[Row].Y * 1254. - .5;
            if (ScanY > 1170.)
            {
                for (int Col = 0; Col <= Cols; ++Col)
                    Shade(Row + Col, WardClothing::Shoe(Job, Back != 0, ScanY, 2. * Col / Cols - 1.));
                if (Row == Last)
                    Shade(Surface.Vertices.Num() - 1, WardClothing::Shoe(Job, Back != 0, ScanY, 1.));
                continue;
            }
            const double Y = 1231. - (Surface.Vertices[Row].Z + Pivot.Z) / Scale;
            const double Band = WardDetail::SockBand(Y);
            if (Band <= 0.) continue;
            for (int Col = 0; Col <= Cols; ++Col)
            {
                const float Rib = Col % 2 ? .04f : 0.f;
                const float Dye = float(Band) * ((Y < 1156. ? .26f : .14f) + Rib);
                Surface.Tint[Row + Col] = FLinearColor(1.f - Dye, 1.f - .8f*Dye, 1.f - .6f*Dye, 1.f);
            }
        }
        return;
    }
    // 前面側セクションに5本まとめて追加し、背面側で同じ形を重複生成しない。
    if (Back || Last < 4 * Ring) return;
    const double Side = Section == 1 ? 1. : -1.;
    for (int Digit = 0; Digit < 5; ++Digit)
    {
        const int Row = Last - (Digit == 0 ? 4 : 1) * Ring;
        const V Origin = (Surface.Vertices[Row] + Surface.Vertices[Row + Cols]) * .5;
        const double Depth = (Surface.Vertices[Row + Cols / 2].X - Origin.X) / Scale;
        const double Width = (Surface.Vertices[Row + Cols].Y - Origin.Y) / Scale;
        const int Start = Surface.Vertices.Num();
        const FVector2D UV = Surface.UV[Row + Cols / 2];
        for (int Level = 0; Level < WardDetail::Rings; ++Level)
        {
            const auto S = WardDetail::Finger(Digit, Side, Depth, Width, WardDetail::SectionT[Level],
                                              WardDetail::Radius[Level]);
            for (int K = 0; K < WardDetail::Sides; ++K)
            {
                const double Angle = 2. * PI * K / WardDetail::Sides;
                const double X = FMath::Cos(Angle), Y = FMath::Sin(Angle);
                const bool Nail = Level >= 5 && Side * Y > .6;
                const double Dorsal = Nail ? Side * (.74 + .15 * FMath::Abs(Y)) : Y;
                Surface.Vertices.Add(Origin + V(S.X + X*S.R, S.Y + Dorsal*S.R, S.Z) * Scale);
                V N(X, Y, X*S.SlopeX + Y*S.SlopeY);
                if (Nail) N.X *= .34;
                if (Level == WardDetail::Rings - 1) N.Z -= .42;
                Surface.Normals.Add(N.GetSafeNormal());
                Surface.UV.Add(UV + FVector2D(Y * 2. / 1254., (Level - 3.) / 1254.));
                const float Tone = Level == 1 || Level == 3 ? .90f : .96f;
                Surface.Tint.Add(Nail ? FLinearColor(1.f, .98f, .97f, 1.f)
                                      : FLinearColor(Tone, Tone*.96f, Tone*.95f, 1.f));
                if (Level == 0) continue;
                const int A = Start + (Level - 1) * WardDetail::Sides + K;
                const int B = A + (K + 1 == WardDetail::Sides ? 1 - WardDetail::Sides : 1);
                Surface.Indices.Append({A, B, A + WardDetail::Sides, A + WardDetail::Sides, B, B + WardDetail::Sides});
            }
        }
        const auto Tip = WardDetail::Finger(Digit, Side, Depth, Width, 1., 0.);
        const int End = Surface.Vertices.Add(Origin + V(Tip.X, Tip.Y, Tip.Z)*Scale);
        Surface.Normals.Add(V(Tip.SlopeX, Tip.SlopeY, -1.).GetSafeNormal());
        Surface.UV.Add(UV);
        Surface.Tint.Add(FLinearColor(.96f, .90f, .89f, 1.f));
        for (int K = 0; K < WardDetail::Sides; ++K)
        {
            const int A = End - WardDetail::Sides;
            Surface.Indices.Append({End, A + K, A + (K + 1) % WardDetail::Sides});
        }
    }
}
