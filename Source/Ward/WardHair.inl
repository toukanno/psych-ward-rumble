#include "WardHairProfile.h"
#include "GroomAsset.h"
#include "GroomComponent.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "HairDescription.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "WardGroomBinding.h"

// 公開の書き込みAPIがない場合だけ、新規グルームの配列と要素型を確認して初期化する。
template<class Element>
static TArray<Element>* WardGroomArray(UGroomAsset &Asset, FName Name)
{
    auto *Array = FindFProperty<FArrayProperty>(Asset.GetClass(), Name);
    auto *Inner = Array ? CastField<FStructProperty>(Array->Inner) : nullptr;
    if (!Inner || Inner->Struct != Element::StaticStruct()) return nullptr;
    return Array->ContainerPtrToValuePtr<TArray<Element>>(&Asset);
}
#endif

// 旧版の生成済みアセットを残し、生成時と実行時で同じ名前を使う。
static FString WardGroomName(int32 Style)
{
    return Style == 5 ? FString(TEXT("MisakiBob_V2")) : FString::Printf(TEXT("Hair%d_V2"), Style);
}

bool AWardMode::BuildWardGroom(int32 Style, UMaterialInterface *HairMaterial)
{
#if WITH_EDITOR
    if (Style < 0 || Style > 6 || !HairMaterial)
        return false;
    const FString Name = WardGroomName(Style);
    FString Path = TEXT("/Game/Real/") + Name;
    UPackage *Package = CreatePackage(*Path);
    auto Groom = NewObject<UGroomAsset>(Package, *Name, RF_Public | RF_Standalone);
    FHairDescription Desc;
    FRandomStream Rng(4815 + Style);
    FHeadSource Head;
    auto Shape = [&](FVector Q) {
        double H = FMath::Clamp((Q.Z - 158.) / 7., 0., 1.);
        double Loft = Style == 3 ? .2 : Style == 4 ? 1.48 : .84;
        double W = Style == 3 ? 1.11 : (Style == 1 || Style == 5) ? .96 : 1.02;
        double S = FMath::Clamp(Q.X, -6.2, 6.2);
        return FVector((Q.Y - 2.7) * (1 + H * .07), (S + .63 * (Q.X - S)) * W * (1 + H * Loft * .09) * .97,
                       (Q.Z - 147) * (Style == 3   ? .98
                                      : Style == 4 ? 1.065
                                                   : 1.) +
                           H * Loft + .63);
    };
    int32 Count = 0;
    for (auto T : Head.Faces)
    {
        if (T.X >= 5999)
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
            double Line = 155. + 11.8 * FMath::SmoothStep(-3., 7.4, Q.Y);
            if (Style == 3)
            {
                if (Q.Z > 166.8 || Q.Y > 2.5)
                    continue;
            }
            if (Style == 2)
                Line += 1.1;
            if (Q.Z < Line + Rng.FRandRange(-.35f, .35f) || Q.Y > 10. || (Q.Z < 161.8 && Q.Y > 0))
                continue;
            const double EdgeWeight = WardHairProfile::Edge(Q.Z, Line);
            auto Root = Shape(Q);
            auto N = FVector(Root.X + 2.2, Root.Y * 1.38, (Root.Z - 13.) * .86).GetSafeNormal();
            auto Dir = FVector(-.8, Root.Y > .5 ? 1. : -1., -1.4);
            if (Style == 1)
                Dir = FVector(-2, -Root.Y * .12, -.6);
            if(Style==5) Dir=FVector(-.58, Root.Y > -1.3 ? 1. : -1., -2.7);
            if (Style == 4)
                Dir.X = .1;
            if (Style == 6)
            {
                const double Top = WardHairProfile::Fringe(Q.Z);
                Dir = FVector(-1.5, WardHairProfile::Parting(Root.Y)*(.65+1.9*Top), -1.55+Top);
            }
            auto D = FVector::VectorPlaneProject(Dir, N).GetSafeNormal();
            double L = WardHairProfile::LengthFactor(EdgeWeight) * Rng.FRandRange(.68f, 1.16f) * (Style == 3 ? 1.4 : Style == 4 ? 3.8 : 3.);
            double Loft = Rng.FRandRange(.18f, .65f) * (Style == 3 ? .43 : Style == 4 ? 1.28 : .83);
            if (Style==6)
            {
                const double Top = WardHairProfile::Fringe(Q.Z);
                L *= .62 + Top*.87;
                Loft *= .76 + Top*.43;
            }
            double Wave = Rng.FRandRange(-.12, .12);
            auto Id = Desc.AddStrand();
            SetHairStrandAttribute(Desc, Id, HairAttribute::Strand::VertexCount, 8);
            for (int k = 0; k < 8; k++)
            {
                double t = k / 7., s = L * t;
                auto P = Root + D * s + N * (WardHairProfile::Offset(EdgeWeight,t) + Loft * FMath::Sin(t * 2.62) - s * s * .054) +
                         FVector::CrossProduct(D, N) * (Wave * FMath::Sin(4 * t));
                if(Style==5){
                    const double Side=Root.Y> -1.3?1.:-1.;
                    double Drape=FMath::SmoothStep(2.,6.,FMath::Abs(Root.Y))*(1.-FMath::SmoothStep(1.,6.,Root.X));
                    P+=FVector(-1.3*t,Side*(1.75*t-1.4*t*t*t),-9.8*t*t*Drape);
                }
                auto Vid = Desc.AddVertex();
                SetHairVertexAttribute(Desc, Vid, HairAttribute::Vertex::Position, FVector3f(P));
                SetHairVertexAttribute(Desc, Vid, HairAttribute::Vertex::Width, float(.012 * WardHairProfile::RadiusFactor(t,EdgeWeight)));
            }
            Count++;
        }
    }
    if (!Count)
        return false;
    Groom->SetNumGroup(1, true, true);
    FHairGroupsMaterial Mat;
    Mat.Material = HairMaterial;
    Mat.SlotName = TEXT("Fibres");
    const bool Bound = WardGroomBinding::Bind(*Groom, Mat, [](UGroomAsset &Asset, const FHairGroupsMaterial &Slot) {
        auto *Materials = WardGroomArray<FHairGroupsMaterial>(Asset, FName(TEXT("HairGroupsMaterials")));
        auto *Rendering = WardGroomArray<FHairGroupsRendering>(Asset, FName(TEXT("HairGroupsRendering")));
        if (!Materials || !Rendering || !Rendering->IsValidIndex(0)) return false;
        Materials->Add(Slot);
        (*Rendering)[0].MaterialSlotName = Slot.SlotName;
        return true;
    });
    if (!Bound)
    {
        UE_LOG(LogTemp, Error, TEXT("Ward: failed to bind material slot for %s"), *Name);
        return false;
    }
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
