#include "GroomAsset.h"
#include "GroomComponent.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "HairDescription.h"
#include "UObject/SavePackage.h"
#endif

bool AWardMode::BuildWardGroom(int32 Style, UMaterialInterface *HairMaterial)
{
#if WITH_EDITOR
    if (Style < 0 || Style > 6 || !HairMaterial)
        return false;
    // 既存のGroomは保持。追加の七三分けは人物0の比較用のみ。
    const bool SidePart = Style==6;
    FString Name = FString::Printf(TEXT("WardGroomV2_%d"), Style);
    if(SidePart)Style=0;
    FString Path = TEXT("/Game/Real/") + Name;
    UPackage *Package = CreatePackage(*Path);
    auto Groom = NewObject<UGroomAsset>(Package, *Name, RF_Public | RF_Standalone);
    FHairDescription Desc;
    FRandomStream Rng(4815 + Style);
    FHeadSource Head;
    int32 Count = 0;
    for (auto T : Head.Faces)
    {
        if (T.X >= 5999 || T.Y >= 5999 || T.Z >= 5999)
            continue;
        auto A = Head.Positions[T.X], B = Head.Positions[T.Y], C = Head.Positions[T.Z];
        if (FMath::Max3(A.Z, B.Z, C.Z) < 155)
            continue;
        int Samples = FMath::RoundToInt(FVector::CrossProduct(B - A, C - A).Size() * 12.);
        for (int j = 0; j < Samples; j++)
        {
            double U = Rng.FRand(), Vv = Rng.FRand();
            if (U + Vv > 1)
            {
                U = 1 - U;
                Vv = 1 - Vv;
            }
            auto Q = A + (B - A) * U + (C - A) * Vv;
            const double Line = WardScalp::Line(Q.Y,Style);
            if (Style == 3)
            {
                if (Q.Z > 166.8 || Q.Y > 2.5)
                    continue;
            }
            if (Q.Z < Line + Rng.FRandRange(-.35f, .35f) || Q.Y > 10. || (Q.Z < 161.8 && Q.Y > 0))
                continue;
            const auto Root = WardScalp::Root(A,B,C,U,Vv,Style);
            auto N = FVector(Root.X + 2.2, Root.Y * 1.38, (Root.Z - 13.) * .86).GetSafeNormal();
            auto Dir = FVector(-.8, Root.Y > .5 ? 1. : -1., -1.4);
            if (Style == 1)
                Dir = FVector(-2, -Root.Y * .12, -.6);
            if(Style==5) Dir=FVector(-.58, Root.Y > -1.3 ? 1. : -1., -2.7);
            if (Style == 4)
                Dir.X = .1;
            const double Crown=FMath::SmoothStep(160.,167.,Q.Z);
            if(SidePart)
                Dir=FVector(-1.4,Root.Y > -2. ? 1.8 : -1.2,-1.9 + 1.4*Crown);
            auto D = FVector::VectorPlaneProject(Dir, N).GetSafeNormal();
            if(N.IsNearlyZero() || D.IsNearlyZero())continue;
            double L = Rng.FRandRange(.68f, 1.16f) * (Style == 3 ? 1.4 : Style == 4 ? 3.8 : 3.);
            double Loft = Rng.FRandRange(.18f, .65f) * (Style == 3 ? .43 : Style == 4 ? 1.28 : .83);
            if(SidePart)
            {
                L*=.56+.69*Crown;
                Loft*=.65+.45*Crown;
            }
            double Wave = Rng.FRandRange(-.12, .12);
            auto Id = Desc.AddStrand();
            SetHairStrandAttribute(Desc, Id, HairAttribute::Strand::VertexCount, 8);
            for (int k = 0; k < 8; k++)
            {
                double t = k / 7., s = L * t;
                auto P = Root + D * s + N * (-.09 + Loft * FMath::Sin(t * 2.62) - s * s * .054) +
                         FVector::CrossProduct(D, N) * (Wave * FMath::Sin(4 * t));
                if(Style==5){
                    const double Side=Root.Y> -1.3?1.:-1.;
                    double Drape=FMath::SmoothStep(2.,6.,FMath::Abs(Root.Y))*(1.-FMath::SmoothStep(1.,6.,Root.X));
                    P+=FVector(-1.3*t,Side*(1.75*t-1.4*t*t*t),-9.8*t*t*Drape);
                }
                auto Vid = Desc.AddVertex();
                SetHairVertexAttribute(Desc, Vid, HairAttribute::Vertex::Position, FVector3f(P));
                SetHairVertexAttribute(Desc, Vid, HairAttribute::Vertex::Width, float(WardScalp::Fibre(Q.Z-Line,t)));
            }
            Count++;
        }
    }
    if (!Count)
        return false;
    Groom->SetNumGroup(1);
    FHairGroupsMaterial Mat;
    Mat.Material = HairMaterial;
    Mat.SlotName = TEXT("Fibres");
    Groom->GetHairGroupsMaterials().Add(Mat);
    Groom->GetHairGroupsRendering()[0].MaterialSlotName = Mat.SlotName;
    Groom->CommitHairDescription(MoveTemp(Desc), EHairDescriptionType::Source);
    if (!Groom->CacheDerivedDatas())
        return false;
    FAssetRegistryModule::AssetCreated(Groom);
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Standalone | RF_Public;
    UE_LOG(LogTemp, Display, TEXT("Ward Groom %d strands %d"), Style, Count);
    return UPackage::SavePackage(
        Package, Groom, *FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension()), Args);
#else
    return false;
#endif
}
