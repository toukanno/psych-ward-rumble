#include "WardMode.h"
#include "WardBodyData.h"
#include "WardPortrait.h"
#include "WardScan.h"
#include "WardFinishes.h"
#include "WardFaceLOD.h"
#include "WardFaceStudy.h"
#include "WardOrbits.h"
#include "WardLens.h"
#include "WardHandData.h"
#include "WardTorsoLOD.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "Components/TextRenderComponent.h"
#include "DynamicRHI.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "UnrealClient.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

#include "MatchRules.h"
#include "CombatRules.h"
#include "Bindings.inl"
#include "Options.inl"
static void PopSound(UObject *Context, float Hz, float End, float Duration)
{
    if (WardVolume <= 0 || FParse::Param(FCommandLine::Get(), TEXT("NoSound")))
        return;
    USoundWaveProcedural *Sound = NewObject<USoundWaveProcedural>();
    Sound->SetSampleRate(24000);
    Sound->NumChannels = 1;
    Sound->Volume = WardVolume;
    Sound->Duration = Duration;
    TArray<int16> Data;
    int Count = FMath::RoundToInt(24000 * Duration);
    float Phase = 0;
    for (int N = 0; N < Count; N++)
    {
        float T = float(N) / Count;
        Phase += 2 * PI * FMath::Lerp(Hz, End, T) / 24000;
        Data.Add(int16(9200 * FMath::Min(1.f, T * 45) * (1 - T) * (1 - T) * FMath::Sin(Phase)));
    }
    Sound->QueueAudio(reinterpret_cast<const uint8 *>(Data.GetData()), Count * sizeof(int16));
    if (auto Audio = UGameplayStatics::SpawnSound2D(Context, Sound))
    {
        Audio->FadeOut(Duration + .04f, 0.f);
    }
}
using V = FVector;
using R = FRotator;
constexpr int Snow = 0xe3f2f6, Ink = 0x162237, Coral = 0xf34b32, Mint = 0x12c7cf, Steel = 0x95adc4, Amber = 0xffb450;
FLinearColor Pig(int C)
{
    return FLinearColor::FromSRGBColor(FColor(C >> 16, (C >> 8) & 255, C & 255));
}
#include "ProceduralMeshComponent.h"
#include "Profiles.inl"
#include "PortraitUV.inl"
namespace
{
struct FWardSurface
{
    TArray<FVector> Vertices, Normals;
    TArray<FLinearColor> Tint;
    TArray<FVector2D> UV, BlendUV, FrontUV, SideUV;
    UMaterialInterface *PortraitMaterial=nullptr;
    TArray<int32> Indices;
    void Row(int Width)
    {
        int N = Vertices.Num();
        if (N <= Width)
            return;
        for (int X = N - Width; X < N - 1; X++)
            Indices.Append({X - Width, X - Width + 1, X, X, X - Width + 1, X + 1});
    }
    UProceduralMeshComponent *Finish(AActor *Owner, USceneComponent *Parent, int Job)
    {
        auto Mesh = NewObject<UProceduralMeshComponent>(Owner);
        Mesh->SetupAttachment(Parent);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        // 予備モデルだけ表裏の写真を2回サンプルする。未生成の旧環境でも従来素材に戻せる。
        if (PortraitMaterial)
        {
            Mesh->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,UV,BlendUV,FrontUV,SideUV,Tint,
                                                TArray<FProcMeshTangent>(),false,false);
            Mesh->SetMaterial(0,PortraitMaterial);
        }
        else
        {
            Mesh->CreateMeshSection_LinearColor(0, Vertices, Indices, Normals, UV, Tint, TArray<FProcMeshTangent>(), false,
                                                false);
            Mesh->SetMaterial(
                0, LoadObject<UMaterialInterface>(
                       nullptr, *(Tint.Num() ? FString::Printf(TEXT("/Game/Real/M_Neck%d.M_Neck%d"), Job, Job)
                                             : FString::Printf(TEXT("/Game/Real/M_Scan%d.M_Scan%d"), Job, Job))));
        }
        Mesh->RegisterComponent();
        return Mesh;
    }
};
UTexture2D *WardPortraitTexture(int ID)
{
    if (!WardPortrait::Valid(ID))return nullptr;
    if (WardPortrait::Female(ID))
        return LoadObject<UTexture2D>(nullptr,TEXT("/Game/Real/WardWomenV1.WardWomenV1"));
    if (ID==0 || ID==2)
        return LoadObject<UTexture2D>(nullptr,TEXT("/Game/Real/WardMenV1.WardMenV1"));
    return LoadObject<UTexture2D>(nullptr,TEXT("/Game/Real/WardMenV2.WardMenV2"));
}
UTexture2D *WardBackTexture(int ID)
{
    constexpr int Scan[]={0,8,2,5,6,9};
    if (!WardPortrait::Valid(ID))return nullptr;
    return LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Real/Scan%d.Scan%d"),Scan[ID],Scan[ID]));
}
FVector2D WardBackUV(int ID,double Row,double Side)
{
    const auto Sample=WardPortrait::RearSample(ID,Side,Row,Portraits[ID]);
    return {Sample.U,Sample.V};
}
#include "WardDetails.inl"
// Share collar shading between the torso and face rim.
FLinearColor WardCollarTint(int Portrait, double Y, double S)
{
    double Shade = 1. - FMath::SmoothStep(190., 232., Y);
    double CenterSkin = 1. - FMath::SmoothStep(.35, .91, FMath::Abs(S));
    double Chest = (1. - FMath::SmoothStep(221., 290., Y)) * CenterSkin;
    double Dark = Portrait == 3 ? .37 : Portrait == 4 ? .20 : .10;
    float Gain = (1. - Shade * .31) * (1. - Dark * FMath::Max(Shade, Chest));
    double Wear = 1. - .022 * FMath::SmoothStep(315., 500., Y) *
                              (.5 + .5 * FMath::Sin(Y * .043 + S * 13.));
    return FLinearColor(Gain * Wear, Gain * Wear * (1. - .06 * Shade), Gain * Wear * (1. - .05 * Shade), 1);
}
void AnatomySection(AActor *Owner, USceneComponent *Parent, int Job, int Portrait, int Section, int Lo, int Hi, V Pivot,
                    double Scale, FContender *Rigged = nullptr, V Elbow = V::ZeroVector, double Sole = 0.)
{
    if (Section == 1 || Section == 2) Hi = FMath::Min(Hi, WardDetail::PalmRow);
    const int Cols = Section == 0 ? 25 : 18;
    UMaterialInstanceDynamic *PortraitMaterial=nullptr;
    if (!Section && !Lo)
    {
        // 追加素材が揃う時だけ新しい形状とUVを使う。表裏は同じインスタンスを共有。
        auto Atlas=WardPortraitTexture(Portrait);
        auto BackPhoto=WardBackTexture(Portrait);
        auto Base=Atlas && BackPhoto ? LoadObject<UMaterialInterface>(nullptr,
            *FString::Printf(TEXT("/Game/Real/M_WardWomenBodyV1_%d.M_WardWomenBodyV1_%d"),Job,Job)) : nullptr;
        if (Base)
        {
            PortraitMaterial=UMaterialInstanceDynamic::Create(Base,Owner);
            if (PortraitMaterial)
            {
                PortraitMaterial->SetTextureParameterValue(TEXT("WardPortraitAtlas"),Atlas);
                PortraitMaterial->SetTextureParameterValue(TEXT("WardBackTexture"),BackPhoto);
            }
        }
    }
    for (int Back = 0; Back <= 1; Back++)
    {
        FWardSurface Surface;
        Surface.PortraitMaterial=PortraitMaterial;
        for (std::size_t Slice = 0; Slice < UE_ARRAY_COUNT(Anatomy); ++Slice)
        {
            const auto &Row = Anatomy[Slice];
            if (Row[0] != Job || Row[1] != Section || Row[2] < Lo || Row[2] > Hi)
                continue;
            double Y = Row[2], L = Row[3 + 2 * Back], H = Row[4 + 2 * Back];
            double Middle = WardBody::Midline(Row);
            double Width = WardBody::UpperArmRadius(Anatomy, Slice);
            double Depth = Width, Shift = 0, ModelRow = Y;
            if (!Section)
            {
                Depth = FMath::Min(87., Width * .76);
                if (!Lo && Y < 225.)
                {
                    const auto Profile = WardBody::FallbackHead(Y, Width, Job);
                    Depth = Profile.HalfDepth;
                    Shift = Profile.Offset;
                }
            }
            else if (Section >= 3)
            {
                // 撮影座標と接地座標を分け、足首のウェイトと靴のUVを維持する。
                const auto Shoe = WardBody::Shoe(Row, Portrait, Sole);
                Width = Shoe.Width;
                Depth = Shoe.Depth;
                Shift = Shoe.Shift;
                ModelRow = Shoe.Row;
            }
            else
                Depth = WardBody::WristDepth(Y, Width);
            if (!Section && Lo > 0 && Y < 236)
            {
                // 接合部50点から鎖骨の高さまで徐々に原画の肩幅・奥行きに戻す。
                double T = FMath::SmoothStep(200., 236., Y);
                Middle *= T;
                Width = FMath::Lerp(Portrait == 3 ? 32. : 28., Width, T);
                Depth = FMath::Lerp(30., Depth, T);
                Shift = -6 * (1 - T);
            }
            double Breadth=Section ? WardBody::Select(WardBody::Breadths,Portrait) :
                                     WardBody::TorsoBreadth(Portrait,Y);
            Middle*=Breadth;
            Width*=Breadth;
            if(!Section) Depth*=WardBody::TorsoDepth(Portrait,Y);
            else if(Section<3) Width*=WardBody::HandWidth(Portrait,Y);
            WardDetailProfile(Section, Y, Width, Depth);
            const double Edge=FMath::Min(6.,(H-L)*.32);
            double U0=L+Edge, U1=H-Edge, OtherU0=0., OtherU1=0.;
            if (PortraitMaterial)
            {
                // 予備モデルのみ、同じ行の反対面も読み、原画の背景が混ざる端を避ける。
                const auto Pad=WardScan::Inset(Job,Section,Row[2],Back!=0);
                U0+=Pad.Left;
                U1-=Pad.Right;
                const double Left=Row[Back?3:5], Right=Row[Back?4:6];
                const auto OtherPad=WardScan::Inset(Job,Section,Row[2],Back==0);
                const double Margin=FMath::Min(6.,(Right-Left)*.32);
                OtherU0=Left+Margin+OtherPad.Left;
                OtherU1=Right-Margin-OtherPad.Right;
            }
            for (int I = 0; I <= Cols; I++)
            {
                double Angle = PI * (double(I) / Cols - .5 + Back), C = FMath::Cos(Angle), S = FMath::Sin(Angle);
                double X = Depth * C + Shift;
                if (!Section && Lo > 0) X += WardBody::CollarRelief(Y,C,S);
                if (!Section && !PortraitMaterial && Y < 187 && Lo == 0 && C > 0)
                {
                    double Nose = FMath::Exp(-FMath::Square((Y - 125) / 17.) - FMath::Square(S / .16));
                    double Brow = FMath::Exp(-FMath::Square((Y - 87) / 13.));
                    const double Lip = FMath::Exp(-FMath::Square(S / .26)) *
                        (FMath::Exp(-FMath::Square((Y - 145.) / 3.5)) + FMath::Exp(-FMath::Square((Y - 152.) / 4.)));
                    // 両端で前後の半面が一致するよう、眉の起伏は正面に限定。
                    X += 14 * Nose + 3 * Brow * C * C + 2.4 * Lip;
                }

                double AcrossBody = Middle + Width * S;
                if (PortraitMaterial)
                    WardPortrait::Fit(Portrait,Job,Y,C,S,X,AcrossBody);
                V Position = V(X, AcrossBody, WardBody::BaseRow - ModelRow) * Scale;
                Surface.Vertices.Add(Position - Pivot);
                double TextureSide=S;
                if (!Section)
                {
                    auto BaseTint = WardCollarTint(Portrait, Y, S);
                    if (Lo == 0 && Y < 198.)
                    {
                        // 一体型の予備モデルは頭頂と顔に襟の影を掛けず、顎下だけで混ぜる。
                        const float ChestMix = float(FMath::SmoothStep(170., 198., Y));
                        BaseTint = FLinearColor::White * (1.f - ChestMix) + BaseTint * ChestMix;
                    }
                    if (PortraitMaterial)
                    {
                        // UV自体は補間せず、反対面の同じ行で採った色を側面だけ混ぜる。
                        const double Span = FMath::Lerp(.48,.25,FMath::SmoothStep(205.,290.,Y));
                        BaseTint.A = float(.5*(1.-FMath::SmoothStep(0.,Span,FMath::Abs(C))));
                        // 頭頂の背景色を避け、耳の外側で写真が帯状に延びるのを抑える。
                        const double Crown = FMath::Lerp(.65,1.,FMath::SmoothStep(25.,46.,Y));
                        const double Ear = FMath::SmoothStep(64.,96.,Y)*(1.-FMath::SmoothStep(139.,169.,Y));
                        const double EdgeWeight = FMath::SmoothStep(.80,1.,FMath::Abs(S));
                        TextureSide = S*Crown*(1.-.255*Ear*EdgeWeight*FMath::Abs(C));
                        const double OtherU = .5*(OtherU0+OtherU1)+(Back?-TextureSide:TextureSide)*.5*(OtherU1-OtherU0);
                        Surface.BlendUV.Add({OtherU/1254.,(Y+.5)/1254.});
                        const auto Photo=WardPortrait::Project(Portrait,Y,S,C,X);
                        Surface.FrontUV.Add(Back ? WardBackUV(Portrait,WardPortrait::RearRow(Portrait,Y),S) :
                                                  FVector2D(Photo.FrontU,Photo.FrontV));
                        Surface.SideUV.Add({Photo.SideU,Photo.SideV});
                        // UV2の左右で正面と後頭部、Gで横顔、Bで頭と制服を選択。Rは襟の陰影。
                        // 首の前面で服用の暗さが顎の影と重ならないようにする。
                        if (Y>170. && Y<221.)
                        {
                            const double Bare=WardPortrait::Ease(-.32,.42,C)*(1.-WardPortrait::Ease(185.,221.,Y));
                            BaseTint.R+=float((1.-BaseTint.R)*(WardPortrait::Female(Portrait)?.48:.32)*Bare);
                        }
                        BaseTint.G=float(Photo.Side);
                        // 原画の服には別人の顎も写る。襟が始まる手前まで本人の首を使う。
                        {
                            const double CenterWeight=WardPortrait::Ease(Job==1?.16:.37,.83,C);
                            const double End=Job==1?222.:Job==0?216.:212.;
                            const double Start=Job==2?193.:190.;
                            const double Keep=1.-WardPortrait::Ease(Start,End,Y);
                            BaseTint.B=float(Photo.Head+(Keep-Photo.Head)*CenterWeight);
                        }
                    }
                    Surface.Tint.Add(BaseTint);
                }
                double Up = !Section && Y < 78 ? (78 - Y) / 47. : 0.;
                Surface.Normals.Add(V(C, S * Depth / FMath::Max(1., Width), Up).GetSafeNormal());
                Surface.UV.Add({((U0+U1)*.5+(Back ? TextureSide : -TextureSide)*(U1-U0)*.5)/1254.,
                                (Y + .5) / 1254.});
            }
            Surface.Row(Cols + 1);
        }
        // Use actual surface slopes for shoulders, sleeves and ankles rather than a flat radial normal.
        const int Ring = Cols + 1, Rows = Surface.Vertices.Num() / Ring;
        for (int Row = 0; Row < Rows; ++Row)
        {
            if (!Section && Lo && Row == 0)
                continue; // The head and torso use identical analytic rim normals.
            for (int Col = 0; Col < Ring; ++Col)
            {
                int Index = Row * Ring + Col;
                V Across = Surface.Vertices[Row * Ring + FMath::Min(Col + 1, Cols)] -
                           Surface.Vertices[Row * Ring + FMath::Max(Col - 1, 0)];
                // 頭を含む予備モデルの両端で、前後から同じ接線を使う。
                if (!Section && !Lo && (Col==0 || Col==Cols))
                    Across=V((Col==0)!=(Back!=0) ? 1. : -1.,0.,0.);
                V Along = Surface.Vertices[FMath::Min(Row + 1, Rows - 1) * Ring + Col] -
                          Surface.Vertices[FMath::Max(Row - 1, 0) * Ring + Col];
                V N = V::CrossProduct(Across, Along).GetSafeNormal();
                if (V::DotProduct(N, Surface.Normals[Index]) < 0)
                    N = -N;
                if (!N.IsNearlyZero())
                    Surface.Normals[Index] = FMath::Lerp(Surface.Normals[Index], N, .75).GetSafeNormal();
            }
        }
        if (!Rows)
            continue;
        // Close the ends at joints, soles and crown.
        int Last = Surface.Vertices.Num() - Cols - 1;
        for (int Offset : {0, Last})
        {
            if (!Section && Lo && Offset == 0)
                continue;
            int Start = Surface.Vertices.Num();
            Surface.Vertices.Add((Surface.Vertices[Offset] + Surface.Vertices[Offset + Cols]) * .5);
            Surface.Normals.Add(V(0, 0, Offset ? -1 : 1));
            FVector2D Mid = Surface.UV[Offset + Cols / 2];
            Surface.UV.Add(Mid);
            if (!Section)
            {
                if (PortraitMaterial)
                {
                    const int At=Offset+Cols/2;
                    Surface.BlendUV.Add(FVector2D(Surface.BlendUV[At]));
                    Surface.FrontUV.Add(FVector2D(Surface.FrontUV[At]));
                    Surface.SideUV.Add(FVector2D(Surface.SideUV[At]));
                    Surface.Tint.Add(FLinearColor(Surface.Tint[At]));
                }
                else Surface.Tint.Add(FLinearColor::White);
            }
            for (int I = 0; I < Cols; I++)
            {
                int A = Offset + I;
                if (Offset)
                    Surface.Indices.Append({Start, A, A + 1});
                else
                    Surface.Indices.Append({Start, A + 1, A});
            }
        }
        WardFinishDetails(Surface, Section, Back, Cols, Scale, Pivot, Job);
        auto Mesh = Surface.Finish(Owner, Parent, Job);
        if (Rigged && !Section)
        {
            if (Lo == 200)
                Rigged->TorsoRimMeshes.Add(Mesh);
        }
        else if (Rigged)
        {
            auto &Arm = (Section >= 3 ? Rigged->TrouserLegs : Rigged->Sleeves).AddDefaulted_GetRef();
            Arm.Mesh = Mesh;
            Arm.Side = Section >= 3 ? Section - 3 : Section - 1;
            Arm.Pivot = Elbow - Pivot;
            Arm.Rest = MoveTemp(Surface.Vertices);
            Arm.Normal = MoveTemp(Surface.Normals);
            Arm.UV = MoveTemp(Surface.UV);
            Arm.Tint = MoveTemp(Surface.Tint);
            Arm.Current = Arm.Rest;
            Arm.Directions = Arm.Normal;
            for (V Pos : Arm.Rest)
                Arm.Weights.Add(FMath::SmoothStep(Section >= 3 ? -9. : -6., Section >= 3 ? 9. : 6., Arm.Pivot.Z - Pos.Z));
        }
    }
}
} // namespace

AWardMode::AWardMode()
{
    DefaultPawnClass = nullptr;
    HUDClass = AWardHUD::StaticClass();
}
AActor *AWardHUD::Root()
{
    auto A = GetWorld()->SpawnActor<AActor>();
    Joint(A, nullptr, V::ZeroVector);
    return A;
}
USceneComponent *AWardHUD::Joint(AActor *A, USceneComponent *Parent, V Pos)
{
    auto C = NewObject<USceneComponent>(A);
    if (Parent)
        C->SetupAttachment(Parent);
    else
        A->SetRootComponent(C);
    C->SetRelativeLocation(Pos);
    C->RegisterComponent();
    return C;
}
UStaticMeshComponent *AWardHUD::Part(AActor *A, V P, V Size, int Color, int Shape, float Glow, USceneComponent *Parent,
                                     R Rot)
{
    if (Series)
        return nullptr;
    auto C = NewObject<UStaticMeshComponent>(A);
    C->SetupAttachment(Parent ? Parent : A->GetRootComponent());
    // 基本形状は初回だけ検索し、GC やエディターでの再読込後は弱参照を再取得する。
    static TWeakObjectPtr<UStaticMesh> BasicMeshes[3];
    auto &BasicMesh = BasicMeshes[Shape == 0 ? 0 : Shape == 1 ? 1 : 2];
    if (!BasicMesh.IsValid())
        BasicMesh = LoadObject<UStaticMesh>(nullptr, Shape == 0   ? TEXT("/Engine/BasicShapes/Cube.Cube")
                                                   : Shape == 1 ? TEXT("/Engine/BasicShapes/Sphere.Sphere")
                                                                : TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    C->SetStaticMesh(BasicMesh.Get());
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetRelativeTransform(FTransform(Rot, P, Size * .01f));
    const uint64 Key = WardFinishes::PaintKey(Color, Glow);
    auto &M = Paints.FindOrAdd(Key);
    if (!M && Base)
    {
        M = UMaterialInstanceDynamic::Create(Base, this);
        auto Tint = Pig(Color);
        const auto Finish = WardFinishes::ForColor(Color);
        M->SetVectorParameterValue(TEXT("Paint"), Tint);
        M->SetVectorParameterValue(TEXT("Glow"), Tint * (Glow + .165f));
        M->SetScalarParameterValue(TEXT("Steel"), Finish.Metallic);
        M->SetScalarParameterValue(TEXT("Finish"), Finish.Roughness);
    }
    if (M) C->SetMaterial(0, M);
    C->SetCastShadow(!Glow && A != Ceiling);
    C->RegisterComponent();
    // Only small, non-emissive pieces in the static ward scenery qualify.
    // Never cull walls, barriers, characters, curtain/privacy geometry or match props.
    if ((A == Room || A == Dividers) && !Glow &&
        FMath::Max3(Size.X,Size.Y,Size.Z) <= 24.)
        DistantDecor.Add(C);
    return C;
}
void AWardHUD::ApplyDetailQuality()
{
    // Preserve the default/high and medium appearance. At low quality,
    // tiny scenery details stop casting shadows and can be culled well beyond close-up range.
    for (auto Weak : DistantDecor)
        if (auto Detail=Weak.Get())
        {
            Detail->SetCastShadow(Options[18]!=0);
            Detail->SetCullDistance(Options[18]==0?2350.f:0.f);
        }
}
void AWardHUD::ApplyLighting()
{
    for (auto &Light : WardLights)
    {
        float Gain = 1.f;
        FLinearColor Color = Light.Color;
        if (Options[20] == 1)
        {
            Gain = 1.20f;
            Color = FMath::Lerp(Light.Color, FLinearColor(.88f, .94f, 1.f), .34f);
        }
        else if (Options[20] == 2)
        {
            Gain = .55f;
            Color = FMath::Lerp(Light.Color, FLinearColor(1.f, .42f, .30f), .55f);
        }
        else if (Options[20] == 3)
        {
            // A readable low-light preset, not an unannounced gameplay blackout.
            Gain = .27f;
            Color = FMath::Lerp(Light.Color, FLinearColor(.67f, .75f, .92f), .32f);
        }
        Light.Component->SetIntensity(Light.Intensity * Gain);
        Light.Component->SetLightColor(Color);
    }
    for (auto DayRay : DayRays)
        DayRay->SetVisibility(Options[20] == 1);
    if (WestSky)
    {
        const auto Sky = Pig(Options[20] == 1 ? 0x99bfd4 : 0x203451);
        WestSky->SetVectorParameterValue(TEXT("Paint"), Sky);
        WestSky->SetVectorParameterValue(TEXT("Glow"), Sky * .65f);
    }
}
void AWardHUD::UpdateAtmosphere()
{
    bool Cinematic = Options[22] && !Options[19];
    bool Weather = Options[23] && !Options[19];
    static const bool Adapt = FParse::Param(FCommandLine::Get(),TEXT("WardAdaptExposure"));
    if (Adapt && Cam)
    {
        auto &Bias = Cam->GetCameraComponent()->PostProcessSettings.AutoExposureBias;
        Bias=float(WardLens::Exposure(Bias,Test ? 1./60 : GetWorld()->GetDeltaSeconds(),
                                          Options[20],Options[21] && ShoulderView && Mode==1,Options[19]!=0));
    }
    if (Torch)
        Torch->SetVisibility(Options[21] && ShoulderView && Mode == 1);
    if (RainMesh)
        RainMesh->SetVisibility(Weather);
    if (DustMesh)
        DustMesh->SetVisibility(Cinematic && Options[18] > 0);
    if (Time - LastAtmosphereUpdate < .10f && Time >= LastAtmosphereUpdate)
        return;
    LastAtmosphereUpdate = Time;
    if (Weather && RainMesh)
        for (int I = 0; I < RainDrops.Num(); ++I)
        {
            const auto &Drop = RainDrops[I];
            float Progress = FMath::Fmod(Drop.Phase + Time * Drop.Speed, 1.f);
            V P = Drop.Base + V(0,0, 300 * (1.f - Progress) + 10);
            RainMesh->UpdateInstanceTransform(I, FTransform(Drop.Rotation, P, V(.008,.014,.035)),
                                              false, I == RainDrops.Num()-1, true);
        }
    if (Cinematic && Options[18] > 0 && DustMesh)
        for (int I = 0; I < DustOrigins.Num(); ++I)
        {
            double T = Time * .24 + I * .83;
            V P = DustOrigins[I] + V(12*FMath::Sin(T), 8*FMath::Cos(T*.7), 10*FMath::Sin(T*.4));
            DustMesh->UpdateInstanceTransform(I, FTransform(R::ZeroRotator,P,V(.006)),
                                              false,I == DustOrigins.Num()-1,true);
        }
    // A subtle, slow brightness drift; never hard flashing. Reduced mode restores the steady lights.
    if (Cinematic && WardLights.Num() >= 4)
    {
        auto &Light = WardLights[WardLights.Num()-4];
        float Gain = Options[20]==1 ? 1.20f : Options[20]==2 ? .55f : Options[20]==3 ? .27f : 1.f;
        Light.Component->SetIntensity(Light.Intensity * Gain * float(.97 + .03 * FMath::Sin(Time*.71)));
    }
}
void AWardHUD::Build()
{
    Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real/M_WardInstancedV1.M_WardInstancedV1"), nullptr, LOAD_NoWarn);
    if (!Base)
        Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/M_Ward.M_Ward"));
    Room = Root();
    Cam = GetWorld()->SpawnActor<ACameraActor>();
    PlayerOwner->bAutoManageActiveCameraTarget = false;
    PlayerOwner->SetViewTarget(Cam);
    auto Camera = Cam->GetCameraComponent();
    Camera->bConstrainAspectRatio = false;
    Torch = NewObject<USpotLightComponent>(Cam);
    Torch->SetupAttachment(Camera);
    Torch->SetRelativeLocation(V(10, 0, -5));
    Torch->SetAttenuationRadius(950);
    Torch->SetInnerConeAngle(18);
    Torch->SetOuterConeAngle(32);
    Torch->SetIntensity(1800);
    Torch->SetLightColor(FLinearColor(1.f, .92f, .78f));
    Torch->SetVisibility(false);
    Torch->RegisterComponent();
    AtmosphericFog = GetWorld()->SpawnActor<AExponentialHeightFog>();
    if (AtmosphericFog)
    {
        auto Fog = AtmosphericFog->GetComponent();
        Fog->SetFogDensity(0.f);
        Fog->SetFogHeightFalloff(.28f);
        Fog->SetStartDistance(160.f);
    }
    auto GlassMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real/M_WardGlassV1.M_WardGlassV1"));
    if (GlassMaterial)
        WindowSheen = UMaterialInstanceDynamic::Create(GlassMaterial, this);
    auto DropMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real/M_WardDropletV2.M_WardDropletV2"), nullptr, LOAD_NoWarn);
    if (!DropMaterial)
        DropMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real/M_WardDropletV1.M_WardDropletV1"));
    if (DropMaterial)
    {
        RainMesh = NewObject<UInstancedStaticMeshComponent>(Room);
        RainMesh->SetupAttachment(Room->GetRootComponent());
        RainMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
        RainMesh->SetMaterial(0, DropMaterial);
        RainMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        RainMesh->SetCastShadow(false);
        RainMesh->SetVisibility(false);
        RainMesh->RegisterComponent();
    }
    auto &Post = Camera->PostProcessSettings;
    Post.bOverride_BloomIntensity = true;
    Post.BloomIntensity = .26f;
    Post.bOverride_VignetteIntensity = true;
    Post.VignetteIntensity = .27f;
    Post.bOverride_AutoExposureBias = true;
    Post.AutoExposureBias = 0;
    auto B = [&](V P, V S, int C, int T = 0, float G = 0) { return Part(Room, P, S, C, T, G); };
    auto Light = [&](V P, int C, float Strength, float Radius, bool Shadow) {
        auto L = NewObject<UPointLightComponent>(Room);
        L->SetupAttachment(Room->GetRootComponent());
        L->SetRelativeLocation(P);
        L->SetLightColor(Pig(C));
        L->SetIntensity(Strength);
        L->SetAttenuationRadius(Radius);
        L->SetSourceRadius(38);
        L->SetCastShadows(Shadow);
        L->RegisterComponent();
        WardLights.Add({L, Pig(C), Strength});
    };
    auto Sign = [&](V P, const TCHAR *Msg, float H, int C) {
        auto T = NewObject<UTextRenderComponent>(Room);
        T->SetupAttachment(Room->GetRootComponent());
        T->SetRelativeLocation(P);
        T->SetRelativeRotation(R(0, 180, 0));
        T->SetHorizontalAlignment(EHTA_Center);
        T->SetWorldSize(H);
        T->SetTextRenderColor(Pig(C).ToFColorSRGB());
        T->SetText(FText::FromString(Msg));
        T->RegisterComponent();
    };
    B({0, 0, -11}, {2600, 3400, 18}, Ink);
    // Two material batches replace 728 individually registered floor components.
    for (int Checker = 0; Checker < 2; ++Checker)
    {
        auto Template = B({0, 0, -3}, {99.8f, 99.8f, 6}, Checker ? WardFinishes::TileA : WardFinishes::TileB);
        auto Tiles = NewObject<UInstancedStaticMeshComponent>(Room);
        Tiles->SetupAttachment(Room->GetRootComponent());
        Tiles->SetStaticMesh(Template->GetStaticMesh());
        Tiles->SetMaterial(0, Template->GetMaterial(0));
        Tiles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Tiles->SetCastShadow(false);
        Tiles->RegisterComponent();
        for (int X = -16; X < 10; X++)
            for (int Y = -14; Y < 14; Y++)
                if (FMath::Abs(X + Y) % 2 == Checker)
                    Tiles->AddInstance(FTransform(R::ZeroRotator, V(X * 100. + 50, Y * 100. + 50, -3),
                                                   V(.998, .998, .06)));
        Template->DestroyComponent();
    }
    B({0, 0, 1185}, {2500, 2900, 10}, 0x405164);
    for (int S : {-1, 1})
    {
        double Y = S * 1350.;
        B({-260, Y, 360}, {2730, 24, 730}, 0xdedbd1);
        B({0, Y - S * 14, 72}, {2400, 6, 144}, 0x949f86);
        B({-260, Y - S * 19, 4}, {2720, 8, 8}, 0x727e74);
        B({-260, Y - S * 15, 326}, {2720, 5, 4}, 0xc0c8c0);
        for (double Z : {12., 107., 151.})
            B({0, Y - S * 19, Z}, {2400, 8, 9}, Z == 151 ? 0x996943 : Steel);

        B({0, S * 1030., .5f}, {1930, 12, 1}, 0x839688);
        for (int J = -1; J <= 1; J++)
        {
            double X = J * 530.;
            double W = S * 1185.;
            for (int U : {-1, 1})
                for (int H : {-1, 1})
                {
                    B({X + U * 42, W + H * 85, 13}, {18, 11, 19}, Ink, 1);
                    B({X + U * 42, W + H * 85, 48}, {6, 6, 69}, Steel, 2);
                }
            B({X, W, 55}, {113, 220, 15}, Steel);
            // シーツは BuildBays で6床分の曲面をまとめて生成する。
            B({X, W + S * 70, 87}, {89, 54, 22}, Snow, 1);
            for (int U : {-1, 1})
            {
                B({X + U * 55, W, 103}, {5, 204, 5}, Steel);
                B({X, W + U * 107, 82}, {115, 7, 57}, Snow);
            }
            B({X + 85, W, 111}, {4, 4, 217}, Steel, 2);
            B({X + 85, W, 216}, {5, 64, 5}, Steel);
            B({X + 85, W + 22, 185}, {12, 23, 42}, 0x89eae3);
        }
    }
    // Glazed nurses station and adjoining bays.
    B({966, 0, 360}, {22, 2900, 720}, 0xd3d2c7);
    auto Panel = [&](double Start, double End, double U0, double U1) {
        FWardSurface Wall;
        Wall.Vertices = {{926, Start, 320}, {926, End, 320}, {926, Start, 0}, {926, End, 0}};
        Wall.Normals.Init(V(-1, 0, 0), 4);
        Wall.UV = {{U0, 0}, {U1, 0}, {U0, 1}, {U1, 1}};
        Wall.Indices = {0, 1, 2, 2, 1, 3};
        Wall.Finish(Room, Room->GetRootComponent(), 3);
    };
    Panel(-480, 480, 0, 1);
    auto Window = [&](V A, V D) {
        FWardSurface Glass;
        V Top(0, 0, 320);
        Glass.Vertices = {A + Top, D + Top, A, D};
        Glass.Normals.Init(V::CrossProduct(D - A, Top).GetSafeNormal() * -1, 4);
        Glass.UV = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
        Glass.Indices = {0, 1, 2, 2, 1, 3};
        Glass.Finish(Room, Room->GetRootComponent(), 4);
        V Normal = Glass.Normals[0];
        if (WindowSheen)
        {
            for (auto &Point : Glass.Vertices)
                Point += Normal * .6;
            auto Layer = Glass.Finish(Room, Room->GetRootComponent(), 4);
            Layer->SetMaterial(0, WindowSheen);
            Layer->SetCastShadow(false);
        }
        if (RainMesh)
        {
            FRandomStream Weather(8127 + RainDrops.Num());
            for (int i = 0; i < 18; ++i)
            {
                V Start = FMath::Lerp(A, D, double(Weather.FRandRange(.04f, .96f))) + Normal * 1.2;
                float Phase = Weather.FRandRange(0.f, 1.f);
                RainDrops.Add({Start, Normal.Rotation(), Phase, Weather.FRandRange(.11f, .31f)});
                RainMesh->AddInstance(FTransform(Normal.Rotation(), Start + V(0, 0, 320 * Phase), V(.008, .014, .035)));
            }
        }
    };
    for (int S : {-1, 1})
    {
        double Y = S * 1310.;
        for (int K = 0; K < 2; K++)
        {
            double X = -1110 + K * 1020.;
            Window({X + (S > 0 ? 1020 : 0), Y, 0}, {X + (S > 0 ? 0 : 1020), Y, 0});
            B({X + 510, Y - S * 5, 92}, {1020, 15, 4}, 0xbdb9aa);
            B({X + 510, Y - S * 4, 52}, {1020, 9, 6}, 0xa07858);
            B({X, Y, 167}, {16, 34, 334}, 0xc7cbc3);
            B({X + 510, Y - S * 6, 162}, {12, 16, 310}, 0xc7cbc3);
            B({X + 510, Y - S * 6, 222}, {1010, 10, 6}, 0xc7cbc3);
            Light({X + 560, Y - S * 156, 262}, 0x93c3ff, 2400, 590, false);
            // Daylight direction from each side window; disabled in the original night preset.
            auto Ray = NewObject<USpotLightComponent>(Room);
            Ray->SetupAttachment(Room->GetRootComponent());
            Ray->SetRelativeLocation(V(X+510,Y-S*12,251));
            Ray->SetRelativeRotation(R(-14,S>0?-90:90,0));
            Ray->SetIntensity(1100);
            Ray->SetLightColor(FLinearColor(.83f,.91f,1.f));
            Ray->SetAttenuationRadius(920);
            Ray->SetInnerConeAngle(28);
            Ray->SetOuterConeAngle(48);
            Ray->SetCastShadows(false);
            Ray->SetVisibility(false);
            Ray->RegisterComponent();
            DayRays.Add(Ray);
        }
    }
    for (int J = -1; J < 2; J++)
        Window({-1550, J * 885. + 443, 0}, {-1550, J * 885. - 443, 0});
    B({-1558, 0, 520}, {12, 2810, 402}, 0xaab3af);
    Ceiling = Root();
    Ceiling->SetActorHiddenInGame(true);
    // 俯瞰で消える天井と、常時表示の寝具・受付を別々の所有者にまとめる。
    TMap<uint64,UInstancedStaticMeshComponent*> Fixtures;
    WardFinishes::Build([&](const WardFinishes::Piece &Item) {
        auto &Batch=Fixtures.FindOrAdd(Item.Batch());
        if (!Batch)
        {
            auto Host=Item.Overhead() ? Ceiling : Room;
            auto Model=Part(Host,V::ZeroVector,V(100.),Item.Color,Item.Shape,Item.Glow);
            if (!Model) return;
            Batch=NewObject<UInstancedStaticMeshComponent>(Host);
            Batch->SetupAttachment(Host->GetRootComponent());
            Batch->SetStaticMesh(Model->GetStaticMesh());
            Batch->SetMaterial(0,Model->GetMaterial(0));
            Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Batch->SetCastShadow(!Item.Overhead() && !Item.Glow);
            Batch->RegisterComponent();
            Model->DestroyComponent();
        }
        Batch->AddInstance(FTransform(R(0,0,Item.Roll),V(Item.X,Item.Y,Item.Z),
                                      V(Item.Depth,Item.Width,Item.Height)*.01f));
    });
    B({0, 0, 965}, {3250, 3000, 17}, 0xc5c6bf);
    // Waiting seats and a small side table under the courtyard windows.
    for (int S : {-1, 1})
    {
        double Y = S * 892.;
        Window({928, Y - 411, 0}, {928, Y + 411, 0});
        B({919, Y, 93}, {16, 824, 5}, 0xa89b89);
        B({913, Y, 54}, {9, 814, 6}, 0x9a704e);
        B({914, Y - S * 406, 167}, {34, 21, 334}, 0xd3ccc1);
        for (int J = -3; J <= 3; J++)
        {
            double T = Y + J * 72.;
            B({849, T, 39}, {57, 70, 12}, 0x375a61);
            B({849, T, 45}, {62, 71, 10}, 0x446d73, 1);
            B({877, T, 65}, {12, 70, 57}, 0x385962);
            B({871, T, 71}, {9, 71, 51}, 0x446d73, 1);
            for (int U : {-1, 1})
            {
                B({848 + U * 21., T, 17}, {5, 5, 34}, Steel, 2);
                B({848 + U * 21., T, 3}, {7, 7, 6}, Ink, 2);
            }
            B({848, T + 34, 58}, {56, 4, 6}, Steel);
            B({826, T + 34, 46}, {4, 4, 24}, Steel);
        }
        B({846, Y - S * 325, 50}, {67, 72, 5}, 0xb79870);
        B({846, Y - S * 325, 25}, {11, 11, 49}, Steel, 2);
        B({846, Y - S * 325, 3}, {54, 54, 5}, Steel, 2);
        for (int J = 0; J < 4; J++)
            B({836. + J, Y - S * 331 + J, 54. + J * 2}, {31, 22, 2}, J % 2 ? Snow : 0x537486);
        B({864, Y - S * 302, 63}, {9, 9, 20}, 0xbcd2ce, 2);
        B({864, Y - S * 302, 75}, {6, 6, 4}, 0x286b84, 2);
    }

    for (int S : {-1, 1})
    {

        for (double Y : {355., 471.})
            B({920, S * Y, 141}, {12, 5, 282}, 0xba996b);
        B({916, S * 412., 280}, {15, 121, 7}, 0xbc9a68);
        B({914, S * 359., 135}, {5, 3, 43}, Steel);
        B({916, S * 296., 174}, {14, 103, 2}, 0xb99868);
        for (int I = 0; I < 3; I++)
            Light({807, S * (182. + I * 399), 280}, I == 0 ? 0xffe4b8 : 0xc2eaff, 2300, 495, false);
    }
    B({900, 0, 125}, {55, 389, 6}, 0xac8359);
    Sign({878,0,71}, TEXT("RECEPTION"), 13, Snow);
    B({919, 0, 98}, {11, 691, 6}, 0xb99469);
    for (int J = -2; J <= 2; J++)
        B({922, J * 95., 209}, {9, 3, 151}, 0x8e8e83);
    B({901, 0, 322}, {122, 2770, 14}, 0xe7e3d7);
    B({847, 0, 311}, {6, 2750, 6}, 0xffebcd, 0, 2);
    B({901, 0, 350}, {100, 2770, 49}, 0xb7c6bb);
    for (int J = -4; J <= 4; J++)
    {
        double W = J * 281.;
        B({869, W, 380}, {178, 277, 4}, 0xd8dbd4);
        B({822, W, 374}, {70, 158, 5}, Steel);
        B({822, W, 370}, {64, 152, 3}, Snow, 0, 3);
    }
    B({800, 0, 345}, {5, 263, 36}, 0x234748);
    Sign({796, 0, 334}, TEXT("03    /    NURSES  STATION"), 22, Snow);
    // Wall-mounted signage and clock stay outside the collision/navigation area.
    B({923, -560, 247}, {7, 108, 31}, 0x32675b);
    Sign({918, -560, 238}, TEXT("EXIT"), 20, Snow);
    B({923, 560, 247}, {7, 108, 31}, 0x526f7c);
    Sign({918, 560, 238}, TEXT("301 - 306"), 15, Snow);
    // A wall-mounted extinguisher, outside the playable movement bounds.
    Part(Room, {911, 685, 54}, {20, 20, 54}, 0xab3432, 2);
    Part(Room, {911, 685, 83}, {12, 12, 8}, Steel, 2);
    B({911, 685, 89}, {8, 25, 5}, Ink);
    B({905, 672, 72}, {4, 4, 26}, Ink);
    B({900, 685, 57}, {2, 13, 15}, Snow);
    B({923, 685, 115}, {5, 45, 18}, 0xa64641);
    Sign({919, 685, 108}, TEXT("FIRE"), 12, Snow);
    Part(Room, {916, 0, 281}, {47, 47, 7}, 0xd4dbd8, 2, 0, nullptr, R(90, 0, 0));
    Part(Room, {911, 0, 281}, {42, 42, 3}, Snow, 2, 0, nullptr, R(90, 0, 0));
    for (int Mark = 0; Mark < 12; ++Mark)
    {
        double Angle = Mark * PI / 6;
        B({908, 17 * FMath::Sin(Angle), 281 + 17 * FMath::Cos(Angle)}, {2, 2.2, 2.2}, Ink);
    }
    B({906, 0, 286}, {2, 2, 12}, Ink);
    B({905, 5, 281}, {2, 13, 2}, Ink);

    // 西棟の腰壁と配膳台から返る色を弱い補助光で近似する。追加の影は生成しない。
    Light({-972, WardCorridor::ExamY, 175}, 0xa6d7cd, 440, 530, false);
    Light({-972, -WardCorridor::ExamY, 175}, 0xffdfbb, 470, 530, false);
    for (int X = -1; X <= 1; X++)
        for (int J = -1; J <= 1; J++)
        {
            double U = X * 606., Y = J * 808.;
            B({U, Y, 1069}, {180, 53, 9}, Ink);
            B({U, Y, 1062}, {170, 44, 6}, Snow, 0, 6);
            Light({U, Y, 408}, J < 0 ? 0xffebd7 : J > 0 ? 0xc9eeff : 0xf2faff, 7200, 1040, J == 0 || X == 0);
        }

    auto DustTemplate = B({0,0,0}, {1,1,1}, 0xd6d6bc, 1, .025f);
    DustMesh = NewObject<UInstancedStaticMeshComponent>(Room);
    DustMesh->SetupAttachment(Room->GetRootComponent());
    DustMesh->SetStaticMesh(DustTemplate->GetStaticMesh());
    DustMesh->SetMaterial(0, DustTemplate->GetMaterial(0));
    DustMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DustMesh->SetCastShadow(false);
    DustMesh->SetVisibility(false);
    DustMesh->RegisterComponent();
    FRandomStream DustRandom(4529);
    for (int Z = 0; Z < 32; ++Z)
    {
        V Origin(DustRandom.FRandRange(-650.f, 650.f), DustRandom.FRandRange(-650.f, 650.f),
                 DustRandom.FRandRange(60.f, 280.f));
        DustOrigins.Add(Origin);
        DustMesh->AddInstance(FTransform(R::ZeroRotator, Origin, V(.006)));
    }
    DustTemplate->DestroyComponent();
    BuildBays();
    for (int K = 0; K < 3; K++)
        Make(K, K);
    Light({-320, -130, 244}, 0xffdfbb, 5400, 720, false);
    Light({-230, 340, 278}, 0xb5ebff, 2850, 610, false);
    Light({191, 22, 252}, 0xffead3, 3800, 575, false);
    Test =
        FParse::Param(FCommandLine::Get(), TEXT("WardTest")) || FParse::Param(FCommandLine::Get(), TEXT("WardBench")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardSeries")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardMatrix")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardProfile")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardVisualQA")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardEnvironmentQA")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardPoseQA")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardFacilityQA")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardHandQA"));
    // 自動撮影とベンチマークの画面・計測条件を保つ。
    bHandheld = !Test && FParse::Param(FCommandLine::Get(), TEXT("WardHandheld"));
    Preferences(false);
    KeyMap(true);
}
void FContender::SkinArms(double Cloth)
{
    auto SkinSurfaces = [Cloth](TArray<FArmSurface> &Surfaces, USceneComponent **Joints)
    {
        for (auto &Arm : Surfaces)
        {
            FQuat Bend = Joints[Arm.Side]->GetRelativeRotation().Quaternion();
            if (Arm.HasBend && Arm.LastCloth == Cloth && Arm.LastBend.Equals(Bend, .0001f))
                continue;
            Arm.LastCloth = Cloth;
            Arm.LastBend = Bend;
            Arm.HasBend = true;
            for (int i = 0; i < Arm.Rest.Num(); i++)
            {
                float W = Arm.Weights[i];
                if (W <= 0)
                    continue;
                auto Q = W >= 1 ? Bend : FQuat::Slerp(FQuat::Identity, Bend, W);
                Arm.Current[i] = Arm.Pivot + Q.RotateVector(Arm.Rest[i] - Arm.Pivot);
                // 前後の半面で同じ重みを使い、縫い目を開かない。
                Arm.Current[i].X += (Arm.Side ? -.24 : .24) * Cloth * WardSecondary::Flex(W);
                Arm.Directions[i] = Q.RotateVector(Arm.Normal[i]);
            }
            Arm.Mesh->UpdateMeshSection_LinearColor(0, Arm.Current, Arm.Directions, Arm.UV, Arm.Tint, {}, false);
        }
    };
    SkinSurfaces(Sleeves, Elbows);
    SkinSurfaces(TrouserLegs, Knees);
}
#include "Locomotion.inl"
#include "Serialization/MemoryReader.h"
#include "WardRig.inl"

namespace
{
struct FHeadSource
{
    TArray<V> Positions;
    TArray<FIntVector> Faces;
    FHeadSource()
    {
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("WardData/Head.bin"))) ||
            Bytes.Num() < 8)
            return;
        FMemoryReader File(Bytes);
        int32 Count = 0, Num = 0;
        File << Count << Num;
        if (Count < 1 || Count > 100000 || Num < 1 || Num > 300000 || Bytes.Num() != 8 + 12 * (Count + Num))
            return;
        for (int32 I = 0; I < Count; I++)
        {
            float X, Y, Z;
            File << X << Y << Z;
            if (File.IsError() || !FMath::IsFinite(X) || !FMath::IsFinite(Y) || !FMath::IsFinite(Z))
            {
                Positions.Reset();
                return;
            }
            Positions.Add(V(X, Y, Z));
        }
        for (int32 I = 0; I < Num; I++)
        {
            int32 A, B, C;
            File << A << B << C;
            // 壊れた面を一部だけ読み込むと首に穴が開くため、頭部全体を従来の形状に戻す。
            if (File.IsError() || A < 0 || B < 0 || C < 0 || A >= Count || B >= Count || C >= Count ||
                A == B || B == C || A == C)
            {
                Faces.Reset();
                Positions.Reset();
                return;
            }
            if (FMath::Min3(Positions[A].Z, Positions[B].Z, Positions[C].Z) > 145.5)
                Faces.Add(FIntVector(A, B, C));
        }
    }
};
} // namespace
#include "MorphBake.inl"
#include "WardHair.inl"
namespace
{
bool FitFace(FContender &F, double Scale)
{
    static const FHeadSource Source;
    if (!Source.Faces.Num())
        return false;
    const bool Study = FParse::Param(FCommandLine::Get(), TEXT("WardVisualQA")) &&
                       FParse::Param(FCommandLine::Get(), TEXT("WardFaceStudy"));
    int ID = F.Portrait;
    const auto NeckFit = WardBody::FitNeck(Anatomy, ID);
    double Width = ID == 3 ? 1.11 : ID == 4 ? 1.02 : (ID == 1 || ID == 5) ? .96 : 1.02;
    double Height = ID == 3 ? .98 : ID == 4 ? 1.065 : 1.;
    TArray<int32> Indices;
    // 各顔写真の頬の左右から採った中間色。頂点色として照明と肌の法線を適用する。
    static const FColor Cheeks[] = {
        FColor(211, 163, 135), FColor(220, 172, 156), FColor(196, 147, 118),
        FColor(185, 125, 94), FColor(188, 147, 130), FColor(229, 180, 165)};
    const FLinearColor Cheek = FLinearColor::FromSRGBColor(Cheeks[ID]);
    F.EyeAxes = V(1., Width*.97, Height)*(Scale/.145);
    for (int EyeSide : {0,1})
        F.EyeCenters[EyeSide]=WardOrbits::Position(WardOrbits::Origin<V>(EyeSide ? 1. : -1.),F.EyeAxes);
    TMap<int, int> Seen, EyeSeen;
    TArray<int> EyeTris;
    // Ordered LOD2 bottom edge, 25 segments per half, paired with the torso.
    static const int Rim[] = {2987, 5857, 5858, 5859, 5860, 5845, 5846, 5847, 5848, 5833, 5834, 5728, 5729,
                              5766, 5908, 5907, 5922, 5921, 5964, 5961, 5974, 5975, 5976, 5960, 5959, 3008,
                              3009, 3010, 3048, 3047, 3046, 3011, 3014, 2850, 2851, 2836, 2837, 2695, 2658,
                              2657, 2763, 2762, 2777, 2776, 2775, 2774, 2789, 2788, 2787, 2786};
    TMap<int, int> Loop;
    for (int K = 0; K < 50; K++)
        Loop.Add(Rim[K], (K + 12) % 50);
    const int *Collar = nullptr;
    for (const auto &Row : Anatomy)
        if (Row[0] == F.Job && !Row[1] && Row[2] == 200)
            Collar = Row;
    if (!Collar)
        return false;
    // The portrait defines the face; the actual job defines the torso scan.
    auto SeamMaterial = LoadObject<UMaterialInterface>(
        nullptr, *FString::Printf(TEXT("/Game/Real/M_WardFaceSeamV4_%d.M_WardFaceSeamV4_%d"), ID, ID));
    const bool SkinPreview=FParse::Param(FCommandLine::Get(),TEXT("WardVisualQA")) &&
                           FParse::Param(FCommandLine::Get(),TEXT("WardSkinSSSPreview"));
    if(SkinPreview)
        SeamMaterial=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(
            TEXT("/Game/Real/M_WardFaceSSSPreviewV4_%d.M_WardFaceSSSPreviewV4_%d"),ID,ID));
    auto CollarScan = LoadObject<UTexture2D>(
        nullptr, *FString::Printf(TEXT("/Game/Real/Scan%d.Scan%d"), F.Job, F.Job));
    const bool CurrentFace = SeamMaterial != nullptr;
    F.ProfileUV = CurrentFace && CollarScan;
    if (!CurrentFace && !SkinPreview)
        SeamMaterial = LoadObject<UMaterialInterface>(
            nullptr, *FString::Printf(TEXT("/Game/Real/M_WardFaceSeamV3_%d.M_WardFaceSeamV3_%d"), ID, ID));
    if (!SeamMaterial && !SkinPreview)
        SeamMaterial = LoadObject<UMaterialInterface>(
            nullptr, *FString::Printf(TEXT("/Game/Real/M_WardFaceSeamV2_%d.M_WardFaceSeamV2_%d"), ID, ID));
    auto RimSlot = [&Loop](int N)
    {
        const int* Slot = Loop.Find(N);
        return Slot ? *Slot : -1;
    };
    F.Skin = NewObject<UProceduralMeshComponent>(F.Body);
    F.Skin->SetupAttachment(F.Head);
    F.Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    for (auto Triangle : Source.Faces)
    {
        if (Triangle.X >= 8243)
            continue;
        bool Globe = Triangle.X >= 7799;
        const V Midpoint=(Source.Positions[Triangle.X]+Source.Positions[Triangle.Y]+Source.Positions[Triangle.Z])/3.;
        const double TempleBand=FMath::SmoothStep(4.6,6.,FMath::Abs(Midpoint.X))*
            FMath::SmoothStep(150.,153.,Midpoint.Z)*(1.-FMath::SmoothStep(159.,162.,Midpoint.Z));
        // 新版は真横を横顔だけで覆い、三角形の途中で写真が切り替わらないようにする。
        const bool Back=WardPortrait::BackOfTriangle(RimSlot(Triangle.X),RimSlot(Triangle.Y),RimSlot(Triangle.Z),
                                                    Midpoint.Y < (F.ProfileUV ? 2. : 2.+2.7*TempleBand));
        for (int N : {Triangle.X, Triangle.Z, Triangle.Y})
        {
            if (Globe)
            {
                if (auto K = EyeSeen.Find(N))
                {
                    EyeTris.Add(*K);
                    continue;
                }
                V Q = Source.Positions[N];
                const V Delta = Q - WardOrbits::Origin<V>(Q.X);
                const V Norm = V(Delta.Y, Delta.X, Delta.Z).GetSafeNormal();
                const V P = WardOrbits::Position(Q,F.EyeAxes);
                int Index = F.Neutral.Add(P);
                F.Normal.Add(WardOrbits::Normal(Norm,F.EyeAxes));
                F.BindPose.Add(Q);
                F.BindIndices.Add(N);
                F.Muscles.Add(FVector4f(0, 0, 0, Q.Z));
                F.FaceUV.Add({0, 0});
                F.CollarUV.Add({0, 0});
                F.DetailUV.Add({0, 0});
                F.Complexion.Add(FLinearColor::White);
                F.FaceMasks.Add(FVector2D(0., 0.));
                F.NeckAnchor.Add(0.f);
                F.FaceRimSlots.Add(-1);
                int J = F.EyeIndices.Add(Index);
                EyeTris.Add(J);
                EyeSeen.Add(N, J);
                F.EyeNormals.Add(Norm);
                double Radius = ID == 3 ? .50 : ID == 1 ? .54 : .525;
                double D = FMath::Sqrt(Delta.X * Delta.X + Delta.Z * Delta.Z);
                F.IrisUV.Add({.5 - Delta.X / (2. * Radius), .5 - Delta.Z / (2. * Radius)});
                F.WhiteUV.Add({.5 - Delta.X * .28, .5 - Delta.Z * .28});
                double White = FMath::SmoothStep(Radius - .115, Radius + .08, D);
                float G = FMath::Lerp(ID == 3 ? .75 : .53, .65, White) *
                          FMath::Lerp(.06, 1., FMath::SmoothStep(.185, .26, D));
                F.EyeTint.Add(FLinearColor(G, G * (.71 + .23 * White), G * (.55 + .36 * White), White));
                continue;
            }
            int Key = N * 2 + int(Back);
            if (int *Existing = Seen.Find(Key))
            {
                Indices.Add(*Existing);
                continue;
            }
            V Q = Source.Positions[N];
            double Z = Q.Z, Side = Q.X;
            double Hair = FMath::Clamp((Z - 158) / 7., 0., 1.);
            double Loft = ID == 3 ? .2 : ID == 4 ? 1.48 : .84;
            double Rise = Hair * Loft;
            double Face = FMath::Clamp((Q.Y - 5.) * .17, 0., 1.);
            double Lateral = (FMath::Clamp(Side, -6.2, 6.2) + .63 * (Side - FMath::Clamp(Side, -6.2, 6.2))) * Width *
                             (1. + Hair * Loft * .09);
            double Depth = (Q.Y - 2.7) * (1 + Hair * .07);
            double Neck = FMath::Clamp((149.1 - Z) / 2.6, 0., 1.);
            Lateral *= .97 - .31 * Neck;
            Depth = FMath::Lerp(Depth, (Q.Y - .85) * .66, Neck);
            V P(Depth, Lateral, (Z - 147) * Height + Rise + .63);
            double A = FMath::Atan2(Side, Q.Y + .5);
            bool Locked = Loop.Contains(N);
            if (Locked)
            {
                A = PI * (Loop[N] / 25. - .5);
                P = V(30 * FMath::Cos(A) - 6, (ID == 3 ? 32. : 28.) * FMath::Sin(A), -NeckFit.Pivot) * .145;
            }
            double C = FMath::Cos(A), S = FMath::Sin(A);
            // Keep both sides of each triangle inside the same photograph.
            double L = Collar[Back ? 5 : 3], H = Collar[Back ? 6 : 4];
            double Mix = Locked ? 1. : 1. - FMath::SmoothStep(147.7, 151.4, Z);
            Mix *= Locked ? 1. : 1. - FMath::SmoothStep(5.8, 9.8, Q.Y);
            double SampleWidth = (H - L) * .5 - FMath::Min(6., (H - L) * .32);
            F.CollarUV.Add(
                {((H + L) * .5 + (Back ? S : -S) * SampleWidth * FMath::Lerp(.5, 1., double(Locked))) / 1254.,
                 200.5 / 1254.});
            if (!Locked)
            {
                double Taper = (1. - FMath::SmoothStep(147., 151.3, Z)) * (1. - FMath::SmoothStep(5.2, 8., Q.Y));
                P.Y = FMath::Lerp(P.Y, (ID == 3 ? 4.5 : 3.96) * NeckFit.Thickness * S, Taper);
                P.X = FMath::Lerp(P.X, 4.1 * NeckFit.Thickness * C - .96, Taper);
                P.Z += NeckFit.LocalZ(Z, Q.Y);
                P.X += WardBody::NeckRelief(Z,Q.Y,Side);
                if (Study && N<5999) P.X += WardOrbits::LipProjection(Side,Q.Y,Z);
            }
            FLinearColor CollarTint = WardCollarTint(ID, 200., S);
            if (F.ProfileUV)
            {
                const auto Photo = WardPortrait::Rig(ID, Side, Q.Y, Z);
                if (Back)
                {
                    const auto Rear = WardPortrait::Rear(ID, Side, Z, Portraits[ID]);
                    F.FaceUV.Add({Rear.U, Rear.V});
                }
                else
                    F.FaceUV.Add({Photo.FrontU, Photo.FrontV});
                F.DetailUV.Add({Photo.SideU, Photo.SideV});
                F.FaceMasks.Add({0., Photo.Side});
            }
            else
            {
                // 旧マテリアルではUV2の用途と顔写真の寸法が異なる。
                F.DetailUV.Add({.5 + Side * .055, (Z - 145.) * .043});
                // 頬の側面と耳の境界では撮影素材の引き伸ばしを抑える。首の拘束は別に扱う。
                const double Patch=Locked ? 0. : FMath::SmoothStep(4.2,6.,FMath::Abs(Side))*
                    FMath::SmoothStep(2.6,4.35,Q.Y)*(1.-FMath::SmoothStep(5.4,8.8,Q.Y))*
                    FMath::SmoothStep(148.,152.,Z)*(1.-FMath::SmoothStep(159.,162.,Z));
                const double Ear=Locked ? 0. : FMath::SmoothStep(6.35,7.35,FMath::Abs(Side))*
                    FMath::SmoothStep(153.,155.3,Z)*(1.-FMath::SmoothStep(160.5,162.4,Z))*
                    (1.-FMath::SmoothStep(3.7,5.6,Q.Y))*FMath::SmoothStep(-2.,-.2,Q.Y);
                // 襟のUVは頭と胴の接合だけに使う。耳は頬よりわずかに赤くする。
                const double SkinWeight = FMath::Max(Patch, Ear) * (1. - Mix);
                if (SkinWeight > 0.)
                {
                    const auto SideColor = Cheek * FLinearColor(1.f, 1.f - .14f * float(Ear), 1.f - .10f * float(Ear));
                    CollarTint = FMath::Lerp(CollarTint, SideColor, float(1. - Mix));
                }
                F.FaceMasks.Add(FVector2D(0., SkinWeight));
                const int *Row = Portraits[ID][FMath::Clamp(FMath::RoundToInt((171.8 - Z) * 5.), 0, 129)];
                double Left = Row[Back ? 3 : 1], Right = Row[Back ? 4 : 2];
                double Center = (Right + Left) * .5;
                double U = Center + (Back ? 1 : -1) * Side *
                                        (ID == 3   ? 32.8
                                         : ID == 4 ? 29.5
                                         : ID == 1 ? 28.8
                                         : ID == 5 ? 30.5
                                         : ID == 2 ? 7.1
                                                   : 6.95);
                double Blend = FMath::Clamp((FMath::Abs(Side) - 4.5) * .38, 0., 1.);
                if (Back || Z > 164 || Z < 149)
                    Blend = 1;
                double Span = FMath::Max(
                    1., FMath::Min(7.7, 8.2 * FMath::Sqrt(FMath::Max(.02, 1 - FMath::Square((Z - 160.) / 11.97)))));
                double Outer = Center + (Back ? 1 : -1) * Side / Span * (Right - Left) * .5;
                U = FMath::Clamp(FMath::Lerp(U, Outer, Blend), Left, Right);
                // Use depth on the sides of the face instead of stretching one column over the ear.
                double Temple = FMath::SmoothStep(5.1, 7.15, FMath::Abs(Side)) * FMath::SmoothStep(148., 154., Z) *
                                (1. - FMath::SmoothStep(161., 165., Z));
                double Arc = FMath::Clamp((Back ? Q.Y + 6.8 : 10.8 - Q.Y) / (Back ? 11.55 : 8.8), 0., 1.);
                double Profile = Center + (Back ? 1. : -1.) * FMath::Sign(Side) * (Right - Left) * (.30 + .174 * Arc);
                U = FMath::Lerp(U, Profile, Temple);
                F.FaceUV.Add(
                    {U / ((ID > 2 || ID == 1) ? 1774. : 1254.), (Row[0] + .5) / ((ID > 2 || ID == 1) ? 887. : 1254.)});
            }
            CollarTint.A = float(Mix);
            if (Study && !Locked && !Back && Mix == 0.)
            {
                const double BrowMask = WardFaceStudy::Brow(ID,Side,Q.Y,Z);
                const double MouthMask = WardFaceStudy::Mouth(N,Side,Q.Y,Z);
                if (BrowMask > 0.)
                {
                    CollarTint = FLinearColor(.13f,.09f,.07f,float(BrowMask));
                    ++F.StudyBrow;
                }
                if (MouthMask > 0.)
                {
                    CollarTint = FLinearColor(.20f,.05f,.05f,float(MouthMask));
                    ++F.StudyMouth;
                }
            }
            F.Complexion.Add(CollarTint);
            // Movement anchoring is anatomical, not dependent on the photo UV blend.
            F.NeckAnchor.Add(Locked ? 1.f : float(1. - FMath::SmoothStep(147.5, 152.4, Z)));
            F.FaceRimSlots.Add(Locked ? Loop[N] : -1);
            if (Locked) F.RimVertices.Add(F.Neutral.Num());
            P *= Scale / .145;
            F.BindPose.Add(Q);
            F.BindIndices.Add(N);
            F.FaceScale = Scale / .145;
            int Index = F.Neutral.Add(P);
            Seen.Add(Key, Index);
            Indices.Add(Index);
            auto Radial = V(Depth, Lateral * 1.34, (Z - 160) * .72).GetSafeNormal();
            F.Normal.Add(
                FMath::Lerp(Radial, V(C, S * 30 / (ID == 3 ? 32. : 28.), 0).GetSafeNormal(), Mix).GetSafeNormal());
            double Eye = FMath::Exp(-FMath::Square((FMath::Abs(Side) - 3.15) / 1.94)) * Face;
            double Brow = Eye * FMath::Exp(-FMath::Square((Z - 162.6) / 1.16));
            double Lip =
                Face * FMath::Exp(-FMath::Square((Z - 153.5) / 1.15) - FMath::Square((FMath::Abs(Side) - 2.1) / 1.6));
            const double LidWeight = N<5999 ? WardOrbits::Lid(Side,Z,Q.Y) : 0.;
            F.Muscles.Add(FVector4f(LidWeight, Brow, Lip, Z));
        }
    }
    // Weld normal contributions across duplicated UV vertices while keeping the fixed rim analytic.
    TArray<V> Welded;
    Welded.Init(V::ZeroVector, Source.Positions.Num());
    for (int T = 0; T + 2 < Indices.Num(); T += 3)
    {
        int A = Indices[T], B = Indices[T + 1], C = Indices[T + 2];
        V N = V::CrossProduct(F.Neutral[B] - F.Neutral[A], F.Neutral[C] - F.Neutral[A]);
        if (V::DotProduct(N, F.Normal[A] + F.Normal[B] + F.Normal[C]) < 0)
            N = -N;
        for (int K : {A, B, C})
            Welded[F.BindIndices[K]] += N;
    }
    TSet<int> EyeVertices;
    for (int K : F.EyeIndices)
        EyeVertices.Add(K);
    for (int K = 0; K < F.Neutral.Num(); ++K)
    {
        if (EyeVertices.Contains(K))
            continue;
        V N = Welded[F.BindIndices[K]].GetSafeNormal();
        if (!N.IsNearlyZero())
        {
            const V Q=F.BindPose[K];
            const double Weight=F.BindIndices[K]<5999 ? WardOrbits::SurfaceWeight(Q.X,Q.Y,Q.Z) : .8;
            F.Normal[K] = FMath::Lerp(F.Normal[K], N, Weight * (1. - F.NeckAnchor[K])).GetSafeNormal();
        }
    }
    F.Skin->CreateMeshSection_LinearColor(0, F.Neutral, Indices, F.Normal, F.FaceUV, F.CollarUV, F.DetailUV, F.FaceMasks,
                                          F.Complexion, TArray<FProcMeshTangent>(), false);
    if (SeamMaterial && CollarScan)
    {
        auto FaceMaterial = UMaterialInstanceDynamic::Create(SeamMaterial, F.Skin);
        FaceMaterial->SetTextureParameterValue(TEXT("WardCollarTexture"), CollarScan);
        F.Skin->SetMaterial(0, FaceMaterial);
        F.SkinPreviewReady=SkinPreview;
        F.StudyReady=Study && F.StudyMouth>0 && F.StudyBrow>0;
    }
    else
    {
        // Keep compatibility until Build.cmd regenerates the materials.
        F.Skin->SetMaterial(
            0, LoadObject<UMaterialInterface>(
                   nullptr, *(ID == 1 || ID == 5 ? FString::Printf(TEXT("/Game/Real/M_Portrait%d.M_Portrait%d"), ID, ID)
                                                 : FString::Printf(TEXT("/Game/Real/M_Dermis%d.M_Dermis%d"), ID, ID))));
    }
    TArray<V> Globes, InitialNormals;
    for (auto N : F.EyeIndices)
    {
        Globes.Add(F.Neutral[N]);
        InitialNormals.Add(F.Normal[N]);
    }
    F.Skin->CreateMeshSection_LinearColor(1, Globes, EyeTris, InitialNormals, F.IrisUV, F.WhiteUV, {}, {}, F.EyeTint, {},
                                          false);
    auto Cornea = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real/M_Cornea_V2.M_Cornea_V2"));
    F.Skin->SetMaterial(1, Cornea);
    F.Skin->RegisterComponent();
    const int HairStyle = ID==0 && FParse::Param(FCommandLine::Get(),TEXT("WardSidePart")) ? 6 : ID;
    const bool ShowHair = !FParse::Param(FCommandLine::Get(), TEXT("WardNoHair"));
    if (ShowHair)
    {
        const FString GroomName = WardGroomName(HairStyle);
        if (auto Asset = LoadObject<UGroomAsset>(
                nullptr, *FString::Printf(TEXT("/Game/Real/%s.%s"), *GroomName, *GroomName)))
        {
            auto Hair = NewObject<UGroomComponent>(F.Body);
            Hair->SetupAttachment(F.Head);
            Hair->SetRelativeScale3D(V(Scale / .145));
            Hair->SetGroomAsset(Asset);
            Hair->RegisterComponent();
            F.GroomRoot = Hair;
        }
    }
    // 撮影時は代替素材や目・髪の欠落を明示して、正常な撮影と区別する。
    F.PortraitReady = CurrentFace && CollarScan && Cornea && EyeTris.Num() > 0 &&
                      (!ShowHair || (F.GroomRoot && F.GroomRoot->IsRegistered()));
    return true;
}
void ApplyMotion(FContender &F, int I, double Speed, float Dt, V Aim, bool Reduced = false)
{
    constexpr int WalkCount = UE_ARRAY_COUNT(WalkCycle), RunCount = UE_ARRAY_COUNT(RunCycle);
    F.Blend = FMath::FInterpTo(F.Blend, Speed > 15 ? 1.f : 0.f, Dt, 11);
    double RunMix = FMath::SmoothStep(250., 350., Speed);
    float WalkRate = 60.f * FMath::Clamp(float(Speed / 165.), 0.f, 1.65f) / WalkCount;
    float RunRate = 60.f * FMath::Clamp(float(Speed / 455.), 0.f, 1.65f) / RunCount;
    F.Walk = FMath::Fmod(F.Walk + Dt * float(FMath::Lerp(double(WalkRate), double(RunRate), RunMix)), 1.f);
    auto Channel = [&](int K)
    {
        float W = F.Walk * WalkCount, Rn = F.Walk * RunCount;
        int Wi = FMath::Min(int(W), WalkCount-1), Ri = FMath::Min(int(Rn), RunCount-1);
        double Walk = FMath::Lerp(WalkCycle[Wi][K], WalkCycle[(Wi+1)%WalkCount][K], W-Wi);
        double Run = FMath::Lerp(RunCycle[Ri][K], RunCycle[(Ri+1)%RunCount][K], Rn-Ri);
        return FMath::Lerp(Walk, Run, RunMix) * F.Blend;
    };
    // 腕は呼吸に同期。足元・移動方向・攻撃姿勢には加算しない。
    F.Breath.Advance(Dt, F.Blend, (100. - F.HP) / 100.);
    const double Idle = F.Breath.Arm(I * .827 + F.Portrait * .217, F.Blend,
                                     F.Fire > 0 || F.Windup > 0 || F.Dash > 0, Reduced);
    double Drop = 0;
    for (int K = 0; K < 2; K++)
    {
        int J = 4 * (1 - K);
        double Thigh = Channel(J), Shin = Channel(J + 1) * .89;
        F.Legs[K]->SetRelativeRotation(R(Thigh, 0, (K ? -1 : 1) * 5. * F.Blend));
        F.Knees[K]->SetRelativeRotation(R(Shin, 0, 0));
        double Length =
            F.BodyScale * (251 * FMath::Cos(FMath::DegreesToRadians(Thigh)) + 320 * FMath::Cos(FMath::DegreesToRadians(Thigh + Shin)));
        Drop = FMath::Max(Drop, Length);
        FQuat Upper = R(Channel(J + 2) + .68*Idle, 0, (K ? -1. : 1.) * (7. + .42*Idle)).Quaternion();
        FQuat Lower = R(9 * (1 - F.Blend) + Channel(J + 3) - .46*Idle, 0, 0).Quaternion();
        if (F.Dash > 0 || F.Windup > 0)
        {
            Upper = R(28, 0, K ? -7 : 7).Quaternion();
            Lower = R(48, 0, 0).Quaternion();
        }
        else if (!K && F.Fire > 0)
        {
            // Fit the captured arm directions in component space, then undo the parent rotation.
            double T = FMath::Clamp(((I ? .93 : .68) - F.Fire) / (I ? .62 : .48), 0., 1.);
            double Position = T * (UE_ARRAY_COUNT(ThrowPose) - 1);
            int A = FMath::Min(int(Position), int(UE_ARRAY_COUNT(ThrowPose)) - 2);
            auto Get = [&](int C) {
                return FMath::Lerp(double(ThrowPose[A][C]), double(ThrowPose[A + 1][C]), Position - A);
            };
            double Mix = FMath::Clamp(FMath::Min(T * 4, (1 - T) * 4), 0., 1.);
            FQuat ThrowUpper =
                FQuat::FindBetweenNormals(V(0, 49, -167).GetSafeNormal(), V(Get(0), Get(1), Get(2)).GetSafeNormal());
            FQuat ThrowLower =
                FQuat::FindBetweenNormals(V(0, 41, -186).GetSafeNormal(), V(Get(3), Get(4), Get(5)).GetSafeNormal());
            Upper = FQuat::Slerp(Upper, ThrowUpper, Mix);
            Lower = FQuat::Slerp(Lower, ThrowUpper.Inverse() * ThrowLower, Mix);
        }
        F.Arms[K]->SetRelativeRotation(Upper);
        F.Elbows[K]->SetRelativeRotation(Lower);
    }
    const double Force = F.Blend * FMath::Sin(F.Walk * 2. * PI) - FMath::Clamp(F.Impact / .21f, 0.f, 1.f);
    const double Sway = F.Secondary.Follow(Force, Dt, !Reduced);
    F.SkinArms(Sway);
    if (F.GroomRoot)
    {
        // 頭頂付近に支点を置き、長髪でも回転量を1度以内に抑える。
        const V Pivot(0,0,16.*F.FaceScale);
        const auto Turn = R(0,0,Sway*(F.Portrait == 5 ? .9 : .34)).Quaternion();
        F.GroomRoot->SetRelativeLocationAndRotation(Pivot - Turn.RotateVector(Pivot), Turn);
    }
    double Z = FMath::Max(-9. * F.BodyScale / .145, Drop - 571. * F.BodyScale) + Channel(8) * .31;
    F.Body->SetActorLocationAndRotation(F.P + V(0, 0, Z),
                                        R(0, Aim.Rotation().Yaw + Channel(10) * .6, Channel(9) * .16));
}
} // namespace
// 初回の遠距離遷移でだけ索引を用意し、境界を越えた時だけ描画セクションを更新。
static void WardUseTorsoLOD(FContender &Person, bool Far)
{
    if (Person.ReducedTorso == Far || Person.TorsoRimMeshes.Num() != 2) return;
    const FProcMeshSection *Parts[2]{};
    for (int Half = 0; Half < 2; ++Half)
    {
        auto *Mesh = Person.TorsoRimMeshes[Half];
        if (!Mesh) return;
        Parts[Half] = Mesh->GetProcMeshSection(0);
        if (!Parts[Half]) return;
    }
    const auto &Current = Parts[0]->ProcIndexBuffer;
    const int Count = Parts[0]->ProcVertexBuffer.Num();
    if (Parts[1]->ProcVertexBuffer.Num() != Count || Parts[1]->ProcIndexBuffer != Current) return;
    if (Person.TorsoFarIndices.IsEmpty())
    {
        TArray<uint32> Reduced;
        Reduced.Reserve(Current.Num());
        const bool Ready = WardTorsoLOD::BuildFar(Anatomy, Person.Job, Count, Current.Num(),
            [&Reduced](int A, int B, int C) {
                Reduced.Add(A); Reduced.Add(B); Reduced.Add(C);
            });
        if (!Ready || Reduced.Num() >= Current.Num()) return;
        Person.TorsoNearIndices = Current;
        Person.TorsoFarIndices = MoveTemp(Reduced);
    }
    const auto &Next = Far ? Person.TorsoFarIndices : Person.TorsoNearIndices;
    for (int Half = 0; Half < 2; ++Half)
    {
        FProcMeshSection Replacement = *Parts[Half];
        Replacement.ProcIndexBuffer = Next;
        Person.TorsoRimMeshes[Half]->SetProcMeshSection(0, Replacement);
    }
    Person.ReducedTorso = Far;
}

void AWardHUD::AnimateFace(int I, const FRotator* Probe)
{
    auto &F = People[I];
    if (!F.Skin || F.Wait > 0 || Mode == 3)
        return;
    // 操作キャラ・メニュー・検査用ポーズは常に等倍。ベンチマークは通常のLODを使う。
    const bool Eligible = I != 0 && Mode == 1 && Cam && !Probe &&
                          (!Test || FParse::Param(FCommandLine::Get(), TEXT("WardBench")));
    const double DistanceSq = Eligible ? V::DistSquared(Cam->GetActorLocation(), F.Body->GetActorLocation()) : 0.;
    const bool Far = WardTorsoLOD::UseFar(DistanceSq, Options[18], F.ReducedTorso, Eligible);
    WardUseTorsoLOD(F, Far);
    F.FaceDetailBand = Eligible ? WardFaceLOD::Band(FMath::Sqrt(DistanceSq), F.FaceDetailBand, Options[18]) : 0;
    const float FacePeriod = WardFaceLOD::Period(F.FaceDetailBand);
    if ((!Probe && Time >= F.LastFace && Time - F.LastFace < FacePeriod) || (!Test && F.Body->IsHidden()))
        return;
    const double FrameGap = Time - F.LastFace;
    F.LastFace = Time;
    const double Offset = I * .827 + F.Portrait * .217;
    const double Phase = Time + Offset;
    const double Blink = WardSecondary::Blink(FMath::Fmod(Phase, 3.48 + .13 * I) - 1.2);
    const double Hurt = FMath::Clamp(double(F.Impact) / .21, 0., 1.);
    const double Fatigue = Mode == 1 ? FMath::Clamp((100. - F.HP) / 100. + (RoundDuration - Left) / (2. * RoundDuration), 0., 1.) : 0.;
    const bool Reduced = Options[19] != 0;
    const double Exert = FMath::Clamp((F.Fire - (I ? .68 : .44)) * 4., 0., 1.);
    const double Tension = Mode != 1 ? 0. : (F.Windup > 0 || F.Dash > 0) ? 1. : Exert;
    double TargetYaw = 0.;
    if (!Probe && Mode == 1 && F.Target >= 0 && F.Target < 6 && People[F.Target].Body &&
        People[F.Target].Wait <= 0 && !Private(F.Target))
    {
        const V Direction = F.Body->GetActorTransform().InverseTransformVectorNoScale(People[F.Target].P - F.P);
        if (!Direction.IsNearlyZero()) TargetYaw = Direction.Rotation().Yaw;
    }
    if (!Probe)
        F.Attention.Step(FrameGap, TargetYaw, F.Body->GetActorRotation().Yaw, Tension, Reduced);
    const double Breath = Mode == 1 ? F.Breath.Sample(Offset) : FMath::Sin(1.58*Time + Offset);
    const int Result = Mode == 2 ? FMath::Sign(Points[F.Side] - Points[1 - F.Side]) : 0;
    const auto FacePose = WardExpression::Sample(F.Attention, Phase, Breath, Hurt, Blink, Fatigue, Result, Reduced);
    const double BrowLift = FacePose.Brow, Squint = FacePose.Squint, Jaw = FacePose.Jaw, Smile = FacePose.Smile;
    F.Head->SetRelativeRotation(Probe ? *Probe : R(FacePose.Pitch, FacePose.Yaw, FacePose.Roll));
    TArray<V> Pose = F.Neutral;
    TArray<FVector2D> UV = F.FaceUV;
    auto &Rig = Rigs[F.Portrait];
    if (!Rig)
        Rig = MakeShared<FWardRig>(F.Portrait);
    if (!F.Fitted)
    {
        for (auto &Ref : F.BindPose)
            Ref = Rig->FitRest(Ref);
        for (int K=0; K<F.FaceMasks.Num(); ++K)
            F.FaceMasks[K].X = Rig->EnamelWeight(F.BindIndices[K]);
        F.Fitted = true;
    }
    bool Solved =
        Rig->Solve(F, Pose, Squint, BrowLift, Smile * .59, Jaw * .47, Hurt, I == 0 && !CaptureOff);
    if (!Solved)
        for (int N = 0; N < Pose.Num(); N++)
        {
            const auto &W = F.Muscles[N];
            double Z = W.W, EyeZ = Z - 160.45;
            double Weight = FMath::Clamp((153.65 - Z) * 2., 0., 1.) * FMath::Clamp((Z - 146.) / 3., 0., 1.) *
                            FMath::Clamp((Pose[N].X - 1.) / 6., 0., 1.);
            Pose[N].Z += W.Y * BrowLift + W.Z * Smile * .49 - Jaw * Weight;
            Pose[N].X -= .24 * Jaw * Weight;
            Pose[N].Y += FMath::Sign(Pose[N].Y) * (.12 * Smile * W.Z - .11 * W.Y * Hurt);
            if (FMath::Abs(EyeZ) < 1.5 && W.X > .02)
            {
                double Fold = W.X * Squint;
                Pose[N].Z -= EyeZ * Fold * F.EyeAxes.Z;
                if (F.ProfileUV)
                {
                    // まぶたの上下で別の肌色を取り、瞳の画像が閉じた目に残るのを避ける。
                    const double SkinZ = 171.8 - (EyeZ >= 0. ? 52. : 61.) * .2;
                    const double SkinV = WardPortrait::Rig(F.Portrait,0.,9.,SkinZ).FrontV;
                    if ((EyeZ >= 0. && SkinV < UV[N].Y) || (EyeZ < 0. && SkinV > UV[N].Y))
                        UV[N].Y = FMath::Lerp(UV[N].Y, SkinV, Fold);
                }
                else
                    UV[N].Y -= Fold * (F.Portrait > 2 ? .054 : .009);
            }
        }
    // Keep the shared contour fixed in torso space during head turns.
    auto Undo = F.Head->GetRelativeRotation().Quaternion().Inverse();
    TArray<V> Normals = F.Normal;
    for (int N = 0; N < Pose.Num(); N++)
    {
        double Mix = F.NeckAnchor[N];
        if (Mix <= 0)
            continue;
        Pose[N] = FMath::Lerp(Pose[N], Undo.RotateVector(F.Neutral[N]), Mix);
        Normals[N] = FMath::Lerp(Normals[N], Undo.RotateVector(F.Normal[N]), Mix).GetSafeNormal();
    }
    F.Skin->UpdateMeshSection_LinearColor(0, Pose, Normals, UV, F.CollarUV, F.DetailUV, F.FaceMasks, F.Complexion, {}, false);
    TArray<V> Globes, Glints;
    const auto Look = R(FacePose.EyePitch, FacePose.EyeYaw, 0).Quaternion();
    for (int K = 0; K < F.EyeIndices.Num(); K++)
    {
        int N = F.EyeIndices[K];
        const V Center = F.EyeCenters[F.Neutral[N].Y < 0. ? 0 : 1];
        Globes.Add(WardOrbits::LookAt(Pose[N], Center, F.EyeAxes, Look));
        Glints.Add(WardOrbits::Normal(Look.RotateVector(F.EyeNormals[K]), F.EyeAxes));
    }
    F.Skin->UpdateMeshSection_LinearColor(1, Globes, Glints, F.IrisUV, F.WhiteUV, {}, {}, F.EyeTint, {}, false);
}
void AWardHUD::RefreshCast()
{
    if (!Lineup && People[3].Body)
    {
        People[3].Body->Destroy();
        People[3] = FContender();
    }
    for (int I = 0; I < (Lineup ? 4 : 3); I++)
        Make(I, Lineup ? 0 : I);
}

void AWardHUD::Make(int I, int Job, int PortraitOverride)
{
    auto &F = People[I];
    if (F.Body)
        F.Body->Destroy();
    F = FContender();
    F.Job = Job;
    F.Side = Job ? 1 : 0;
    F.Body = Root();
    auto A = F.Body;
    if (Job == 1)
    {
        F.Cart = Joint(A, A->GetRootComponent(), V::ZeroVector);
        InstallFittings(A, F.Cart, WardCorridor::Group::Trolley);
        LoadCargo(F);
        F.Cart->SetVisibility(false, true);
    }
    auto BodyRoot = A->GetRootComponent();
    int Cast[4] = {0, 3, 4, 5};
    int Teams[4][3] = {{0, 5, 3}, {3, 5, 4}, {4, 5, 0}, {5, 0, 4}};
    F.Portrait = Job ? Job : Mode ? Teams[Lead][I % 3] : Cast[I];
    // Rotate the off-duty cast member into the second staff slot.
    if (Mode && Job && I % 3 == 2)
        F.Portrait = 12 - Teams[Lead][0] - Teams[Lead][1] - Teams[Lead][2];
    if (PortraitOverride >= 0 && PortraitOverride < 6)
        F.Portrait = PortraitOverride;
    if (Series)
        return;
    MakeQuilt(F);
    const double Scale = WardBody::BodyScale(F.Portrait);
    F.BodyScale = Scale;
    F.Walk = FMath::Fmod(I * .137f, 1.f);
    F.Head = Joint(A, BodyRoot, V(0, 0, WardBody::FitNeck(Anatomy,F.Portrait).Height() * Scale));
    bool Ready = FitFace(F, Scale);
    AnatomySection(A, BodyRoot, Job, F.Portrait, 0, Ready ? 200 : 0, 800, V::ZeroVector, Scale, &F);
    if (Job)
    {
        const double BadgeScale = Scale / .145;
        Part(A, V(79, -48, 905) * Scale, V(1.2, 6.2, 3.4) * BadgeScale, 0xe8ece8);
        Part(A, V(84, -48, 911) * Scale, V(.5, 4.8, .6) * BadgeScale, 0x446d73);
    }
    for (int K = 0; K < 2; K++)
    {
        const auto Sleeve = WardBody::FitLimb(Anatomy, Job, 1 + K, F.Portrait);
        const auto Leg = WardBody::FitLimb(Anatomy, Job, 3 + K, F.Portrait);
        V Shoulder = V(0, Sleeve.Root, WardBody::BaseRow - WardBody::ShoulderRow) * Scale;
        V Elbow = V(0, Sleeve.Bend, WardBody::BaseRow - WardBody::ElbowRow) * Scale;
        V Hip = V(0, Leg.Root, WardBody::BaseRow - WardBody::HipRow) * Scale;
        V Knee = V(0, Leg.Bend, WardBody::BaseRow - WardBody::KneeRow) * Scale;
        F.Arms[K] = Joint(A, BodyRoot, Shoulder);
        F.Elbows[K] = Joint(A, F.Arms[K], Elbow - Shoulder);
        F.Legs[K] = Joint(A, BodyRoot, Hip);
        F.Knees[K] = Joint(A, F.Legs[K], Knee - Hip);
        AnatomySection(A, F.Arms[K], Job, F.Portrait, 1 + K, 230, 750, Shoulder, Scale, &F, Elbow);
        // Continuous skinned trousers avoid two overlapping rigid knee caps.
        AnatomySection(A, F.Legs[K], Job, F.Portrait, 3 + K, 570, 1240, Hip, Scale, &F, Knee, Leg.LastRow);
    }
}

#include "Bays.inl"
#include "WardCargo.inl"
#include "WardPatrol.inl"
#include "WardQuilt.inl"
#include "WardMoment.inl"
void AWardHUD::Award(int Side)
{
    if (Mode != 1)
        return;
    if (FirstSide == -1)
        FirstSide = Side;
    Streak[1 - Side] = 0;
    BestRun[Side] = FMath::Max(BestRun[Side], ++Streak[Side]);
    ++Points[Side];
    if (WardRules::WonOnScore(Practice, Points[0], Points[1], RoundTarget))
        FinishRound();
}
void AWardHUD::FinishRound()
{
    Mode = 2;
    if (Test || RoundSaved) return;
    RoundSaved = true;
    // Latest local match only; no camera, player identifiers or raw input are persisted.
    FString Result = FString::Printf(TEXT("{\"schema\":1,\"seed\":%d,\"role\":%d,\"cast\":%d,\"arena\":%d,\"target\":%d,\"duration\":%d,\"seconds\":%.2f,\"patient\":%d,\"staff\":%d,\"cpu\":%d,\"practice\":%s}"),
        MatchCode,Choice,Lead,RoundArena,RoundTarget,RoundDuration,RoundTime,Points[0],Points[1],Options[15],Practice?TEXT("true"):TEXT("false"));
    const FString Path=FPaths::ProjectSavedDir()/TEXT("LastMatch.json");
    if(!WardStoreText(Result,Path))UE_LOG(LogTemp,Warning,TEXT("Last match summary could not be written"));

}
V AWardHUD::SafeSpawn(int I) const
{
    const bool Staff = People[I].Side != 0;
    V Best = SpawnLane(I,Staff);
    double Score = -1.e9;
    for (double Lane : {Best.X,0.,-422.,422.,-211.,211.,-633.,633.})
    {
        V Candidate(Lane,Best.Y,0);
        if (WallHit(Candidate,40)) continue;
        double Enemy=1200, Ally=250;
        for(int K=0;K<6;++K)
        {
            if(K==I || Private(K) || People[K].Wait>0)continue;
            double Distance=V::Dist2D(Candidate,People[K].P);
            if(People[K].Side==People[I].Side)Ally=FMath::Min(Ally,Distance);
            else Enemy=FMath::Min(Enemy,Distance);
        }
        double Value=WardCombat::SpawnCost(Enemy,Ally);
        if(Value>Score){Score=Value;Best=Candidate;}
    }
    return Best;
}
void AWardHUD::BeginRound(int K)
{
    ResetMoments();
    ResetCargo();
    Patrol.Reset();
    QuiltPressed = false;
    if (!ReplaySeed)
    {
        auto Preset = WardRules::PresetFor(Test && !Matrix ? 0 : Options[16]);
        RoundTarget=Preset.Score;
        RoundDuration=Preset.Seconds;
        RoundArena=Test && !Matrix ? 0 : Options[17];
    }
    Lounge->SetActorHiddenInGame(RoundArena != 1);
    RoundSaved=false;
    if (!Series)
    {
        if (!ReplaySeed)
            MatchCode = Test ? 42 : FMath::RandRange(1000, 9999);
        ReplaySeed = false;
        MatchRandom.Initialize(MatchCode);
    }
    Deal[0] = Deal[1] = ShotCount = RepeatKO = 0;
    FirstSide = -1;
    Streak[0] = Streak[1] = BestRun[0] = BestRun[1] = 0;
    for (int k = 0; k < 3; k++)
        Casts[k] = Hits[k] = 0;
    PopSound(this, 250, 1050, .29f);
    EndCall(-1);
    NextCall = (Test && !Series) ? 89.f : RoundDuration - MatchRandom.FRandRange(3.f, 7.f);
    NoticeTime = 0;
    RoundTime = 0;
    TitleSettings = EditKeys = Choosing = false;
    KeyMessage.Empty();
    Shake = 0;
    Choice = K;
    LookYaw = K ? -90 : 90;
    ArmLength = 1;
    ShoulderView = Options[12] != 0;
    CamPitch = ManualHold = 0;
    HitClock = 0;
    Flash = 0;
    WallFlash=0;
    Mode = 1;
    Left = RoundDuration;
    Points[0] = Points[1] = 0;
    for (auto &S : Shots)
        S.Body->Destroy();
    Shots.Reset();
    for (int I = 0; I < 6; I++)
    {
        Make(I, I < 3 ? (K ? (I == 1 ? 3 - K : K) : 0) : (K ? 0 : (I == 4 ? 2 : 1)));
        auto &F = People[I];
        F.P = SpawnLane(I, F.Side != 0);
        F.Body->SetActorLocation(F.P);
    }
}
void AWardHUD::Damage(int I, int J, float D, V Dir)
{
    auto &F = People[J];
    if (!WardCombat::Vulnerable(Private(J),F.Wait,F.Safe,F.Dash) || Mode != 1)
        return;
    if (!J || !I)
        PopSound(this, 184, 42, .115f);
    if (!J)
    {
        HitClock = .6f;
        LastAngle = (People[I].P - F.P).Rotation().Yaw;
    }
    Deal[I ? 1 : 0] += int(FMath::Min(D, F.HP));
    if (D >= 30 && !People[I].SpecialHit)
    {
        People[I].SpecialHit = true;
        Hits[People[I].Job]++;
    }
    F.HP -= D;
    F.Impact = .23f;
    F.V += Dir * (D > 30 ? 1150 : 365);
    if (!J || !I)
        Shake = J ? .08f : .19f;
    if (F.HP <= 0)
    {
        PopSound(this, 670, 55, .38f);
        F.Windup = 0;
        F.Dash = 0;
        F.Wait = 2.5f;
        if (F.Cart) F.Cart->SetVisibility(false,true);
        F.Quilt.Cancel();
        PoseQuilt(F);
        MarkMoment(WardMoment::Kind::Knockout, F.P);
        F.Charging = false;
        F.Fire = 0;
        F.Impact = 0;
        F.HP = 0;
        People[I].KOs++;
        if (F.SpawnAge <= 3)
            RepeatKO++;
        Award(People[I].Side);
    }
}
namespace
{
const TCHAR* WardOutcome(int Ours,int Theirs)
{
    return Ours==Theirs?TEXT("引き分け"):Ours>Theirs?TEXT("勝利！"):TEXT("敗北");
}
constexpr double ThrowRange=1280.;
constexpr double PillowWidth=61.;
constexpr double BodyRadius=37.5;
constexpr double PillowHit=BodyRadius+PillowWidth*.5;
double AimOpacity(double Distance){return Distance>ThrowRange?.26:1.;}
}
void AWardHUD::DressShot(AActor *A, int Kind)
{
    if (Kind == 0)
    {
        Part(A, {0, 0, 0}, {42, PillowWidth, 21}, 0xf5eee3, 1);
        Part(A, {0, 0, 0}, {33, 49, 10}, 0xe1e1dc);
        for (int U : {-1, 1})
            for (int H : {-1, 1})
                Part(A, {15. * U, 23. * H, 0}, {9, 11, 7}, 0xf4f1e7, 1);
    }
    else if (Kind == 1)
    {
        Part(A, {0, 0, 0}, {18, 18, 28}, Snow, 2);
        Part(A, {0, 0, 0}, {18.4, 18.4, 13}, 0x22778c, 2);
        Part(A, {0, 0, 16}, {12, 12, 5}, 0x214c66, 2);
    }
    else if (Kind == 2)
    {
        Part(A, {0, 0, -7}, {31, 31, 9}, 0x753826, 2);
        Part(A, {0, 0, -12}, {29, 29, 3}, 0x402426, 2);
        Part(A, {0, 0, 6}, {10, 10, 22}, 0x923d24, 2);
        Part(A, {0, 0, 16}, {19, 19, 14}, 0xa34d2d, 1);
    }
    else if (Kind == -2)
    {
        Part(A, {0, 0, 0}, {190, 190, 21}, 0x692c21, 2);
        Part(A, {0, 0, -14}, {181, 181, 8}, 0x311815, 2);
        Part(A, {0, 0, 15}, {175, 175, 11}, Steel, 2);
        Part(A, {0, 0, 55}, {52, 52, 90}, 0x7c3e22, 2);
        Part(A, {0, 0, 97}, {91, 91, 69}, 0x874825, 1);
    }
    else
        for (int K = 0; K < 8; K++)
            Part(A, R(0, K * 45, 0).RotateVector(V(244, 0, 0)), {65, 92, 31}, Snow, 1);
}
void AWardHUD::AdvanceMatch(float Elapsed)
{
    // Bound physics work on a stalled frame while preserving elapsed match time.
    float Remaining=FMath::Min(.25f,Elapsed);
    if (Mode==1 && !Practice)
    {
        const double Skip=FMath::Min(Left,double(Elapsed-Remaining));
        Left-=Skip;
        RoundTime+=float(Skip);
    }
    while(Remaining>0 && Mode==1){
        float Slice=FMath::Min(.05f,Remaining);
        Play(Slice);
        Remaining-=Slice;
    }
}
int AWardHUD::ProjectileContact(int ShooterIndex, V Old, V Next, bool FirstStep, double &Fraction, bool Reflected) const
{
    const V Delta=Next-Old;
    Fraction=WallFraction(Old,Next);
    if(FirstStep && !Sight(People[ShooterIndex].P,Old))Fraction=0;
    int Hit=-1;
    for(int K=0;K<6;++K)
    {
        const auto &Target=People[K];
        if(Target.Side==People[ShooterIndex].Side ||
            !WardCombat::Vulnerable(Private(K),Target.Wait,Target.Safe,Target.Dash))continue;
        const V Relative=Old-(Target.P+V(0,0,114));
        const double T=WardCombat::FirstContact(Relative.X,Relative.Y,Relative.Z,Delta.X,Delta.Y,Delta.Z,
            People[ShooterIndex].Job && !Reflected ? 51. : PillowHit);
        if(T<Fraction && T<=1 && Sight(Old+Delta*T,Target.P)){Fraction=T;Hit=K;}
    }
    return Hit;
}
void AWardHUD::Play(float Dt)
{
    if (Mode != 1)
        return;
    // A practice score can already exceed seven when normal play is restored.
    if (WardRules::WonOnScore(Practice, Points[0], Points[1], RoundTarget))
    {
        FinishRound();
        return;
    }
    // 試合終了時刻までの部分だけをイベントにも渡す。処理落ちで時間切れなら得点させない。
    if (!Practice)
    {
        if (Left <= 0)
        {
            FinishRound();
            return;
        }
        Dt = FMath::Min(Dt, float(Left));
    }
    WallFlash=FMath::Max(0.f,WallFlash-Dt);
    RoundTime += Dt;
    HitClock -= Dt;
    Flash -= Dt;
    if ((NoCall || Practice) && CallState)
        EndCall(-1);
    StepCargo(Dt);
    const bool WasWarning = Patrol.Warning(), WasQuiet = Patrol.Quiet();
    Patrol.Advance(Dt,Left,Practice,CallState,false,FMath::Max(Points[0],Points[1]));
    if (!WasWarning && Patrol.Warning()) PopSound(this,590,940,.14f);
    if (!WasQuiet && Patrol.Quiet())
    {
        MarkMoment(WardMoment::Kind::Patrol,People[0].P);
        PopSound(this,490,280,.08f);
    }
    UpdateCall(Dt);
    if (!Practice)
        Left = Left-Dt < 1.e-5 ? 0. : Left-Dt;
    if (Mode != 1)
        return;
    if (Left <= 0)
    {
        FinishRound();
        return;
    }
    const bool StartGuard=QuiltPressed;
    QuiltPressed=false;
    for (int I = 0; I < 6; I++)
    {
        auto &F = People[I];
        F.Quilt.Tick(Dt);
        if (F.Wait > 0)
        {
            F.Wait -= Dt;
            F.Power=FMath::Max(0.f,F.Power-Dt);

            F.P = Constrain(F.P, F.P + F.V * Dt);
            F.V *= FMath::Exp(-Dt * 6);
            F.Body->SetActorLocation(F.P + V(0, 0, 78 + FMath::Min(120.f, (2.5f - F.Wait) * 250)));
            F.Body->AddActorLocalRotation(R(560 * Dt, 0, 260 * Dt));
            F.Body->SetActorScale3D(V(KnockScale(F.P,F.Wait,F.Body->GetActorQuat())));
            if (F.Wait <= 0)
            {
                F.P = SafeSpawn(I);
                F.Dash = 0;
                F.Wait = 0;
                F.SpawnAge = 0;
                F.Blend = 0;
                F.Impact = 0;
                F.Body->SetActorLocationAndRotation(F.P, R(0, F.Side ? -90. : 90., 0));
                if (F.Cart)
                    F.Cart->SetVisibility(false, true);
                if (!I)
                    LookYaw = F.Side ? -90 : 90;
                F.V = V::ZeroVector;
                F.Body->SetActorScale3D(V::OneVector);
                F.HP = 100;
                F.Safe = 1.5f;
            }
            continue;
        }
        if (Private(I))
            continue;
        V Previous = F.P;
        F.SpawnAge += Dt;
        F.Impact -= Dt;
        F.Safe -= Dt;
        F.Fire -= Dt;
        F.Power -= Dt;
        F.Dash -= Dt;
        if (F.Windup > 0)
        {
            F.Windup -= Dt;
            if (F.Windup <= 0)
            {
                F.Dash = .31f;
                F.V = F.Drive * 1640;
                PopSound(this, 180, 665, .27f);
            }
        }
        if (F.Cart)
            F.Cart->SetVisibility(F.Dash > 0 || F.Windup > 0, true);
        int J = -1;
        double D = 10000, Best = 1.e9;
        for (int K = 0; K < 6; K++)
        {
            if (Private(K))
                continue;
            auto &Q = People[K];
            double Dist = V::Dist(F.P, Q.P);
            if (Q.Side != F.Side && Q.Wait <= 0)
            {
                int Allies=0;
                for(int A=0;A<6;++A)
                    if(A!=I && People[A].Side==F.Side && People[A].Wait<=0 && !Private(A) && People[A].Target==K) ++Allies;
                double Score=WardCombat::TargetCost(Dist,Sight(F.P,Q.P),
                    !WardCombat::Vulnerable(false,Q.Wait,Q.Safe,Q.Dash),F.Target==K,Allies,I || Test);
                if (Score < Best)
                {
                    Best = Score;
                    J = K;
                    D = Dist;
                }
            }
            if (K != I && Dist < 103 && Q.Wait <= 0)
                {
                    const V Away=Dist>.001?(F.P-Q.P).GetSafeNormal():V(I<K?-1.:1.,0,0);
                    F.P=SeparateFighter(F.P,Away*(103-Dist)*.38f,F.Side==Q.Side);
                }
        }
        F.Target = J;
        bool Clear = J >= 0 && D<=ThrowRange && Sight(F.P, People[J].P);
        V Aim = J < 0 ? V(1, 0, 0) : (People[J].P - F.P).GetSafeNormal();
        const float Phase = RoundTime * 2 + (MatchCode % 64) * .17f;
        V Move = Aim * (D > 420 ? 1. : D < 227 ? -.7f : 0.) +
                 V(-Aim.Y, Aim.X, 0) * FMath::Sin(Phase + I) * .71f;
        const auto Cpu = WardRules::CpuFor(Options[15]);
        auto Down = [this](FKey Key) { return PlayerOwner->IsInputKeyDown(Key); };
        if (!I && !Test)
            Move = R(0, ShoulderView ? LookYaw : 0, 0)
                       .RotateVector(V(Down(Bound[0]) - Down(Bound[1]), Down(Bound[3]) - Down(Bound[2]), 0));
        if (!I && !Test)
        {
            V Stick(PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftY),
                    PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_LeftX), 0);
            double Dead = .05 * Options[11];
            if (Stick.Size() > Dead)
                Move += R(0, ShoulderView ? LookYaw : 0, 0)
                            .RotateVector(Stick.GetSafeNormal() * (Stick.Size() - Dead) / (1. - Dead));
        }
        bool Escort = CallState == 1 && (I == Couple[0] || I == Couple[1]);
        bool Attend = CallState == 2 && I == Responder && (I || Test);
        bool Auto = I || Test;
        bool Evading=false;
        if (Auto && (I || !IdleTrial) && !Escort && !Attend)
        {
            for (const auto &Danger : Shots)
                if (Danger.Owner == -2 && !Danger.Landed && People[Danger.Caster].Side != F.Side &&
                    V::Dist2D(F.P, Danger.P) < 210)
                {
                    Move = (F.P - Danger.P + V(2, 1, 0)).GetSafeNormal();
                    Evading=true;
                }
            for (const auto &Other : People)
                if (Other.Side != F.Side && Other.Windup > 0 && V::Dist2D(F.P, Other.P) < 520 &&
                    FVector::DotProduct(Other.Drive, F.P - Other.P) > 0)
                {
                    V Side(-Other.Drive.Y,Other.Drive.X,0);
                    if(V::DotProduct(Side,F.P-Other.P)<0)Side=-Side;
                    Move=Side;Evading=true;
                }
        }
        if (Auto && !Evading && J >= 0 && Bay(F.P) != Bay(People[J].P))
            Move = (ViaDoor(F.P, People[J].P) - F.P).GetSafeNormal();
        if (Escort || Attend)
        {
            V Dst = Door(CallBay);
            if (Escort)
                Dst += V(I == Couple[0] ? 55 : -55, FMath::Sign(Dst.Y) * 160, 0);
            else
                Dst.Y -= FMath::Sign(Dst.Y) * 88;
            Move = (ViaDoor(F.P, Dst) - F.P).GetClampedToMaxSize(35) / 35.;
            if (Move.Size() > .1)
                Aim = Move.GetSafeNormal();
            F.Charging = false;
            F.V = V::ZeroVector;
            F.Windup = 0;
            F.Dash = 0;
            F.Safe = .1f;
        }
        if (Auto && !Escort && !Attend && !Evading)
            Move = RightLane(F.P, Move);
        // When the immediate direction is blocked, try both deterministic tangents.
        if (Auto && Move.SizeSquared()>.05)
        {
            V Direction=Move.GetSafeNormal(), Step=Direction*80;
            if(V::Dist2D(F.P,Constrain(F.P,F.P+Step))<35)
            {
                V BestMove=Move;
                double BestProgress=0;
                for(float Angle:{45.f,-45.f,90.f,-90.f})
                {
                    V Candidate=R(0,Angle,0).RotateVector(Direction);
                    V Delta=Constrain(F.P,F.P+Candidate*80)-F.P;
                    double Progress=Delta.Size2D()+V::DotProduct(Delta,Direction)*.35;
                    if(Progress>BestProgress){BestProgress=Progress;BestMove=Candidate;}
                }
                Move=BestMove;
            }
        }
        // 構えは1回の押下につき1回。CPUは最高難度のみ、正面から届く枕に反応する。
        if (Patrol.Quiet() || Escort || Attend)
            F.Quilt.Cancel();
        else if (F.Job && F.Safe<=0 && F.Quilt.Cooldown<=0. && F.Dash<=0 && F.Windup<=0)
        {
            if (!Auto && StartGuard)
                F.Quilt.Start(F.Job,Aim.Rotation().Yaw);
            else if (Auto && (I || !IdleTrial) && Options[15]==2)
                for (const auto &Incoming : Shots)
                {
                    if (Incoming.Owner<0 || Incoming.Reflected || People[Incoming.Owner].Job!=0) continue;
                    const V Delta=F.P+V(0,0,114)-Incoming.P;
                    if (Delta.Size()>315. || V::DotProduct(Delta.GetSafeNormal(),Incoming.V.GetSafeNormal())<.98 ||
                        V::DotProduct(Aim,Delta.GetSafeNormal())>-.3 || !Sight(F.P,Incoming.P))continue;
                    F.Quilt.Start(F.Job,(-Incoming.V).Rotation().Yaw);
                    break;
                }
        }
        const bool CanAttack=!Patrol.Quiet() && !F.Quilt.Visible() && !Escort && !Attend;
        if (!CanAttack) F.Charging=false;
        if ((I || !IdleTrial) && CanAttack && Clear && F.Fire <= 0 &&
            (I ? D < 1200 : Test || AutoFire || Down(EKeys::Gamepad_RightTrigger) || Down(Bound[5]) || Down(Bound[4])))
        {
            F.Fire = I ? Cpu.AttackInterval : .68f;
            F.Charging = true;
        }
        if (!Clear)
            F.Charging = false;
        if (F.Charging && F.Fire <= (I ? .62f : .44f))
        {
            F.Charging = false;
            ShotCount++;
            auto A = Root();
            DressShot(A, F.Job);
            A->SetActorLocation(F.P + Aim * 47 + V(0, 0, 114));
            Shots.Add({A, F.P + Aim * 47 + V(0, 0, 114), Aim * 1280, I, 0});
            if (!I)
                PopSound(this, 330, 620, .075f);
        }
        if ((I || !IdleTrial) && CanAttack && Clear && F.Power <= 0 &&
            (I || Test ? D < (F.Job == 0   ? 286
                              : F.Job == 1 ? 490
                                           : 750)
                       : Down(EKeys::Gamepad_FaceButton_Bottom) || Down(Bound[6]) || Down(Bound[7])))
        {
            if (!I)
                PopSound(this, 119, 920, .36f);
            Casts[F.Job]++;
            F.SpecialHit = false;
            F.Power = I ? Cpu.SpecialInterval : 6.f;
            if (F.Job == 1)
            {
                F.Windup = .29f;
                F.Drive = Aim;
                F.Charging = false;
            }
            else
            {
                V Center = F.Job ? People[J].P : F.P;
                for (int K = 0; K < 6; K++)
                    if (!F.Job && People[K].Side != F.Side && Sight(Center, People[K].P) &&
                        V::Dist(Center, People[K].P) < (F.Job ? 189 : 332))
                        Damage(I, K, 54, (People[K].P - F.P).GetSafeNormal());
                auto A = Root();
                A->SetActorLocation(Center);
                DressShot(A, F.Job ? -2 : -1);
                Shots.Add({A, Center, V::ZeroVector, F.Job ? -2 : -1, 0, I});
            }
        }
        if (F.Windup > 0 || F.Dash > 0)
        {
            Aim = F.Drive;
            Move = V::ZeroVector;
            F.Charging = false;
        }
        if (F.Dash > 0)
            for (int K = 0; K < 6; K++)
                if (People[K].Side != F.Side && Sight(F.P, People[K].P) && V::Dist(F.P, People[K].P) < 158 &&
                    People[K].Safe <= 0)
                {
                    float PriorHP = People[K].HP;
                    Damage(I, K, 31, F.Drive);
                    if (People[K].HP < PriorHP)
                        People[K].Safe = .38f;
                }
        if (Mode != 1)
            return;
        double Speed = (Escort || Attend) ? 485. : (I ? Cpu.Speed : 435.f);
        if (!I && IdleTrial)
            Move = V::ZeroVector;
        F.P += (Move.GetClampedToMaxSize(1) * Speed + F.V) * Dt;
        if (F.Dash <= 0)
            F.V *= FMath::Exp(-Dt * 7);
        V Wish = F.P;
        F.P = Constrain(Previous, Wish);
        if (F.Dash > 0 && V::Dist2D(F.P, Wish) > 1)
        {
            F.Dash = 0;
            F.V = V::ZeroVector;
            if (F.Job==1 && !F.SpecialHit)
            {
                SpillCargo(I);
                MarkMoment(WardMoment::Kind::Spill,F.P);
            }
            if (F.Cart)
                F.Cart->SetVisibility(false, true);
            PopSound(this, 320, 55, .13f);
        }
        if (!Series)
        {
            ApplyMotion(F, I, FMath::Min(Speed, V::Dist2D(Previous, F.P) / FMath::Max(.0001f, Dt)), Dt, Aim, Options[19] != 0);
            if(Patrol.Quiet()) WardPatrolPose(F,I,Patrol.Elapsed(),Options[19]!=0);
            PoseQuilt(F);
        }
    }
    for (int N = Shots.Num() - 1; N >= 0; N--)
    {
        auto &S = Shots[N];
        S.Age += Dt;
        S.P += S.V * Dt;
        bool Gone = S.Age > 1.64f;
        if (S.Owner == -3)
        {
            S.V.Z -= 1150 * Dt;
            S.Body->SetActorLocationAndRotation(S.P, R(S.Age * 530, 300 * S.Age, 0));
            Gone = S.P.Z < 8;
        }
        else if (S.Owner == -2)
        {
            constexpr float Fall = .52f;
            float t = FMath::Clamp((S.Age - .26f) / .26f, 0.f, 1.f);
            S.Body->SetActorLocationAndRotation(S.P + V(0, 0, 24 + 185 * (1 - t * t)), R(0, (1. - t) * 170, 0));
            if (!S.Landed && S.Age >= Fall)
            {
                S.Landed = true;
                for (int k = 0; k < 6; k++)
                    if (People[k].Side != People[S.Caster].Side && V::Dist2D(People[k].P, S.P) < 189 &&
                        Sight(S.P, People[k].P))
                    {
                        float Prior = People[k].HP;
                        Damage(S.Caster, k, 34, (People[k].P - S.P).GetSafeNormal());
                        S.Connected |= People[k].HP < Prior;
                    }
                PopSound(this, 119, 34, .27f);
                Flash = 1.26f;
                MarkMoment(S.Connected ? WardMoment::Kind::Approved : WardMoment::Kind::Rejected, S.P);
                Callout = S.Connected ? TEXT("承認済") : TEXT("要再提出");
            }
            if (S.Age > .78f)
                S.Body->SetActorHiddenInGame(true);
            Gone = S.Age > 2.4f;
        }
        else if (S.Owner == -1)
        {
            S.Body->SetActorLocationAndRotation(S.P + V(0, 0, 112), R(0, S.Age * 650, 0));
            Gone = S.Age > .46f;
        }
        else
        {
            const V Old=S.P-S.V*Dt;
            // 飛距離の上限を超えた区間に当たり判定を出さない。
            const V Delta=(S.P-Old).GetClampedToMaxSize(FMath::Max(0.,ThrowRange-S.Distance));
            S.P=Old+Delta;
            S.Distance+=Delta.Size();
            Gone|=S.Distance>=ThrowRange-1.e-6;
            double First=2;
            const int Hit=ProjectileContact(S.Owner,Old,S.P,S.Age<=Dt,First,S.Reflected);
            if(Hit>=0)
            {
                auto &Defender = People[Hit];
                if (Defender.Quilt.Reflect(People[S.Owner].Job,S.Reflected,false,(-S.V).Rotation().Yaw))
                {
                    // 接触点から逆方向へ投げ返す。陣営だけ変更し、枕の大きさと威力を保つ。
                    S.P = Old + Delta*First;
                    S.Owner = Hit;
                    S.Reflected = true;
                    S.V = -S.V;
                    S.Distance = 0.;
                    S.Age = 0.f;
                    S.Body->SetActorLocation(S.P);
                    PoseQuilt(Defender);
                    MarkMoment(WardMoment::Kind::Return, Defender.P);
                    PopSound(this,390,990,.12f);
                    continue;
                }
                Damage(S.Owner,Hit,People[S.Owner].Job && !S.Reflected ? 11:14,S.V.GetSafeNormal());
                Gone=true;
            }
            else if(First<=1)
            {
                LastWallImpact=Old+Delta*First;
                WallFlash=.22f;
                Gone=true;
            }
            S.Body->SetActorLocationAndRotation(Old+Delta*FMath::Min(1.,First),R(520*S.Age,350*S.Age,0));

        }
        if (Gone)
        {
            S.Body->Destroy();
            Shots.RemoveAtSwap(N);
        }
        if (Mode != 1)
            return;
    }
}
void AWardHUD::Show()
{
    float W = Canvas->SizeX, H = Canvas->SizeY, U = FMath::Min(W / 1280, H / 720);
    int PatientColor = HighContrast ? 0xffcc33 : Coral, StaffColor = HighContrast ? 0x69bfff : Mint;
    auto Bar = [&](float X, float Y, float Width, float Height, FLinearColor C) {
        DrawRect(C, X * W, Y * H, Width * W, Height * H);
    };
    auto Label = [&](const FString &Text, float X, float Y, float Scale, int C = Snow, float MaxWidth = .94f) {
        Scale *= 1.43f * TextSize;
        float TW, TH;
        UFont *Font = GEngine->GetLargeFont();
        GetTextSize(Text, TW, TH, Font, U * Scale);
        const float Available=W*FMath::Min(MaxWidth,2.f*FMath::Min(X,1.f-X));
        if(TW>Available && Available>0){Scale*=Available/TW;GetTextSize(Text,TW,TH,Font,U*Scale);}
        DrawText(Text, FLinearColor(0, 0, 0, .82), X * W - TW * .5f + U, Y * H + U, Font, U * Scale);
        DrawText(Text, Pig(C), X * W - TW * .5f, Y * H, Font, U * Scale);
    };
    FLinearColor BG(.006f, .013f, .028f, .89f);
    if (ViewingMoment())
    {
        const auto &Hilight=*Highlights;
        Bar(.21f,.035f,.58f,.079f,BG);
        Label(Hilight.Caption(),.5f,.05f,1.03f,Amber,.55f);
        Bar(.21f,.86f,.58f,.077f,BG);
        Label(Pad ? TEXT("珍プレー再生    ×0.75      X / B  戻る") : TEXT("珍プレー再生    ×0.75      V / ESC  戻る"),
              .5f,.873f,.89f,Snow,.55f);
        const float Progress=float(FMath::Min(1.,Hilight.Elapsed/Hilight.Film.Length()));
        Bar(.21f,.931f,.58f*Progress,.006f,Pig(Mint));
        return;
    }
    auto DrawSettings = [&]() {
        if (EditKeys)
        {
            Bar(.23, .07, .54, .86, BG);
            Label(TEXT("操作設定   /   キー割り当て"), .5, .105, 1.2, Amber);
            for (int i = 0; i < ActionCount; i++)
            {
                float Y = .185f + i * .048f;
                if (ActionIndex == i)
                    Bar(.29, Y - .005, .42, .048, Pig(0x215863));
                Label(Actions[i], .4, Y, .93);
                Label(KeyName(i), .612, Y, .92, i == ActionIndex ? Amber : Snow);
            }
            Label(KeyMessage, .5, .744, .85, Amber);
            Label(TEXT("↑ ↓  選択    ENTER  変更    DELETE  初期化"), .5, .812, .82);
            Label(TEXT("TAB / ESC   設定に戻る"), .5, .864, .79);
        }
        else
        {
            Bar(.22, .018, .56, .963, BG);
            Label(TitleSettings ? TEXT("タイトル    /    設定") : TEXT("一時停止    /    設定"), .5, .045, 1.26, Amber);
            constexpr int PageSize=15;
            const int First=FMath::Clamp(MenuIndex - PageSize/2,0,NumOptions - PageSize);
            Label(FString::Printf(TEXT("%d / %d"), MenuIndex+1, NumOptions),.716f,.056f,.70f,Steel);
            for (int i = First; i < First+PageSize; i++)
            {
                float Y = .110f + (i-First) * .046f;
                if (MenuIndex == i)
                    Bar(.27, Y - .005, .46, .039, Pig(0x215863));
                Label(OptionNames[i], .408, Y, .82, Snow, .25);
                FString Value = Options[i] ? TEXT("ON") : TEXT("OFF");
                switch (i)
                {
                case 0:
                    Value = FString::FromInt(Options[i] * 25) + TEXT("%");
                    break;
                case 1:
                    Value = FString::FromInt(int(ViewFov));
                    break;
                case 2:
                    Value = FString::FromInt(Options[i] + 1);
                    break;
                case 3:
                    Value = Options[i] ? TEXT("右") : TEXT("左");
                    break;
                case 4:
                case 5:
                case 6:
                case 11:
                    Value = FString::FromInt(Options[i]);
                    break;
                case 7:
                    Value = HighContrast ? TEXT("黄 / 青") : TEXT("赤 / 緑");
                    break;
                case 9:
                    Value = AutoFire ? TEXT("自動") : TEXT("長押し");
                    break;
                case 12:
                    Value = Options[i] ? TEXT("肩越し") : TEXT("俯瞰");
                    break;
                case 14:
                    Value = Pad ? TEXT("A") : TEXT("ENTER");
                    break;
                case 15:
                    Value = Options[i] == 0 ? TEXT("やさしい") : Options[i] == 2 ? TEXT("むずかしい") : TEXT("ふつう");
                    break;
                case 16:
                    Value=Options[i]==1?TEXT("短期戦"):Options[i]==2?TEXT("長期戦"):TEXT("標準");
                    break;
                case 17:
                    Value=Options[i]?TEXT("談話室"):TEXT("病棟");
                    break;
                case 18:
                    Value=Options[i]==0 ? TEXT("低") : Options[i]==1 ? TEXT("中") : TEXT("高");
                    break;
                case 19:
                    Value=Options[i] ? TEXT("軽減") : TEXT("標準");
                    break;
                case 20:
                    Value=Options[i]==0 ? TEXT("夜間") : Options[i]==1 ? TEXT("明るい") : Options[i]==2 ? TEXT("非常灯") : TEXT("消灯風");
                    break;
                }
                Label(Value, .637, Y, .82, MenuIndex == i ? Amber : Snow, .18);
            }
            if(!PreferencesSaved)Label(TEXT("設定を保存できません（今回のみ適用）"),.5,.825,.68,Amber);
            Label(TitleSettings
                      ? (Pad ? TEXT("十字キー  設定    START / B  戻る") : TEXT("↑ ↓  項目     ← →  変更     P / ESC  戻る"))
                      : (Pad ? TEXT("十字キー  設定    START  再開    B  役変更    BACK  終了")
                             : TEXT("↑ ↓  項目     ← →  変更     P  再開     B  役変更     ESC  終了")),
                  .5, .844, .8, Amber);
            Label(Pad ? TEXT("左 移動   RT 攻撃   LT 布団返し   A 必殺技   X ノック   Y 視点")
                      : FString::Printf(TEXT("%s 攻撃  %s 必殺技  %s 布団返し  %s ノック  %s 視点  TAB キー変更"), *KeyName(4),
                                        *KeyName(6), *KeyName(10), *KeyName(8), *KeyName(9)),
                  .5, .909, .76);
        }
    };
    if (!Mode)
    {
        Bar(0, 0, 1, .157f, BG);
        Label(TEXT("WARD   /   03     +     NIGHT SHIFT"), .5f, .011f, 1.91f);
        auto Preset=WardRules::PresetFor(Options[16]);
        Label(FString::Printf(TEXT("精神病棟大乱闘 / 3 対 3 ・ %d点先取 %d秒 ・ %s"),Preset.Score,Preset.Seconds,
            Options[17]?TEXT("談話室"):TEXT("病棟")), .5f, .092f, 1.12f, Amber);
        Bar(0, .784f, 1, .216f, BG);
        float CX = Lineup ? .165f + Cursor * .223f : .271f + Cursor * .229f;
        Bar(CX - .071, .79, .142, .006, Pig(Amber));
        if (Lineup)
        {
            const TCHAR *Names[] = {TEXT("悠  ゆう"), TEXT("誠  まこと"), TEXT("蓮  れん"), TEXT("美咲  みさき")};
            for (int n = 0; n < 4; n++)
            {
                const FString Name = Pad ? FString(Names[n]) : FString::Printf(TEXT("[%d] %s"), n + 1, Names[n]);
                Label(Name, .165 + n * .223, .813, 1.32, n == Cursor ? Amber : Snow);
            }
        }
        else
        {
            Label(Pad ? TEXT("患者") : TEXT("[ 1 ]    患者"), .271f, .808f, 1.42f, Coral);
            Label(Pad ? TEXT("看護師") : TEXT("[ 2 ]    看護師"), .5f, .808f, 1.42f, Mint);
            Label(Pad ? TEXT("医師") : TEXT("[ 3 ]    医師"), .729f, .808f, 1.42f, Mint);
        }
        if (!Lineup)
        {
            Label(TEXT("回転まくら"), .271, .873, .83, Amber);
            Label(TEXT("カート突進"), .5, .873, .83, Amber);
            Label(TEXT("巨大ハンコ"), .729, .873, .83, Amber);
        }
        const TCHAR *Partners[] = {TEXT("美咲・誠"), TEXT("美咲・蓮"), TEXT("美咲・悠"), TEXT("悠・蓮")};
        Label(Lineup ? FString::Printf(TEXT("仲間   %s"), Partners[Cursor]) : FString(TEXT("")), .5, .873, .83, Amber);
        // 最初の入力までは、キーボードとパッドのどちらでも進めることを案内する。
        const TCHAR *Controls = TEXT("十字キー / ← → 選択    A / ENTER 決定    Y / TAB 患者一覧    START / P 設定");
        if (InputMethodKnown)
            Controls = Pad ? TEXT("十字キー 選択    A 決定    Y 患者一覧    START 設定    BACK 終了")
                           : TEXT("TAB 患者一覧    ← → 選択    ENTER 決定    P 設定    ESC 終了");
        Label(Controls, .5, .935, .82);
        if (TitleSettings)
            DrawSettings();
        return;
    }
    for (int I = 0; I < 6; I++)
    {
        auto &F = People[I];
        if (Private(I) || F.Wait > 0)
            continue;
        auto P = Project(F.P + V(0, 0, 203));
        if ((ShoulderView && !I) || P.Z <= 0 || P.X < .035*W || P.X > .965*W || P.Y < .05*H || P.Y > .95*H)
            continue;
        if (F.Impact > 0)
        {
            auto Hit = Project(F.P + V(0, 0, 120));
            for (int N = 0; N < 12; N++)
            {
                double Angle = N * PI / 6 + .2;
                float Rad = (1 - F.Impact / .23f) * 67 + 21;
                FVector2D D(FMath::Cos(Angle) * U, FMath::Sin(Angle) * U);
                DrawLine(Hit.X + D.X * Rad, Hit.Y + D.Y * Rad, Hit.X + D.X * (Rad + F.Impact * 115),
                         Hit.Y + D.Y * (Rad + F.Impact * 115), Pig(N % 2 ? Amber : Snow), F.Impact * 23 * U);
            }
        }
        Bar(P.X / W - .032f, P.Y / H, .064f, .012f, BG);
        Bar(P.X / W - .031f, P.Y / H + .002f, .062f * F.HP / 100, .008f, Pig(F.Side ? StaffColor : PatientColor));
        if (P.Y > .15 * H && P.Y < .85 * H)
        {
            Bar(P.X / W - .036, P.Y / H - .033, .072, .033, BG);
            Label(FString::Printf(TEXT("%s %d"),
                                  !I                         ? TEXT("自分")
                                  : F.Side == People[0].Side ? TEXT("＋")
                                                             : TEXT("×"),
                                  int(F.HP)),
                  P.X / W, P.Y / H - .031, .63, !I ? Amber : Snow);
            if (F.Safe > 0)
                Bar(P.X / W - .032, P.Y / H + .014, .064 * FMath::Min(F.Safe / 1.5f, 1.f), .004, Pig(Amber));
        }
    }
    Bar(.3f, 0, .4f, .097f, BG);
    Label(FString::Printf(TEXT("患者   %d"), Points[0]), .38f, .022f, 1.18f, PatientColor);
    Label(Practice ? FString(TEXT("練習")) : FString::FromInt(FMath::CeilToInt(Left)), .5f, .015f,
          Left <= 10 ? 1.8f : 1.52f, Left <= 10 ? Amber : Snow);
    if ((Points[0] == RoundTarget-1 || Points[1] == RoundTarget-1) && Mode == 1 && !Practice)
        Label(TEXT("あと1点"), .763, .028, .94, Amber);
    Label(FString::Printf(TEXT("%d   医療"), Points[1]), .62f, .022f, 1.18f, StaffColor);
    auto &User = People[0];
    auto Line3 = [&](V A, V B, int Color, float Size) {
        auto Start = Project(A), End = Project(B);
        if (Start.Z > 0 && End.Z > 0)
            DrawLine(Start.X, Start.Y, End.X, End.Y, Pig(Color), Size * U);
    };
    auto Circle = [&](V Center, double Radius, int Color) {
        for (int j = 0; j < 32; j++)
        {
            auto P = [&](int k) {
                return Center + V(Radius * FMath::Cos(k * PI / 16), Radius * FMath::Sin(k * PI / 16), 8);
            };
            Line3(P(j), P(j + 1), Color, 2);
        }
    };
    if (Mode == 1)
    {
        if(WallFlash>0 && !Options[19]){
            const double Reach=40.-WallFlash*125.;
            for(int Sign:{-1,1}){
                V Axis(Reach,Reach*Sign,Reach);
                Line3(LastWallImpact-Axis,LastWallImpact+Axis,Amber,3);
            }
        }
        if(User.Target>=0 && User.Wait<=0 && !Private(User.Target)){
            const auto& Opponent=People[User.Target];
            const double Range=V::Dist2D(Opponent.P,User.P);
            if(Opponent.Wait<=0 && Sight(User.P,Opponent.P)){
                auto Point=Project(Opponent.P+V(0,0,194));
                auto Color=Pig(Amber);
                Color.A=AimOpacity(Range);
                if(Point.Z>0)for(int Sign:{-1,1})
                    DrawLine(Point.X+Sign*10*U,Point.Y-7*U,Point.X,Point.Y,Color,2*U);
            }
        }
        for(auto& Fighter:People)
            if(!Fighter.Body->IsHidden() && Fighter.Wait<=0 && Fighter.Safe>0 && Fighter.Safe<=.6f)
                Circle(Fighter.P,50.+Fighter.Safe*32.,Amber);
        if(CallState==2 && Responder==0){
            const V Center=Door(CallBay)+V(0,0,6);
            for(int Sign:{-1,1}){
                auto Edge=[&](int X){return Center+V(X,Sign*FMath::Sqrt(166.*166-X*X),0);};
                for(int X=-100;X<100;X+=10)Line3(Edge(X),Edge(X+10),ReadyToKnock()?Mint:Amber,3);
                Line3(Edge(100*Sign),Center+V(100*Sign,0,0),Amber,2);
                Line3(Edge(-100*Sign),Center-V(100*Sign,0,0),Amber,2);
            }
        }
        for (auto &Other : People)
            if (Other.Windup > 0)
                for (int Sign : {-1, 1})
                {
                    V Start = Other.P + V(-Other.Drive.Y, Other.Drive.X, 0) * Sign * 48 + V(0, 0, 5);
                    V Stop = Constrain(Start, Start + Other.Drive * 510);
                    Line3(Start, Stop, Amber, 3);
                }
        for (auto &Effect : Shots)
        {
            if (Effect.Owner == -1)
                Circle(Effect.P, 332, PatientColor);
            if (Effect.Owner != -2)
                continue;
            if (!Effect.Landed)
                Circle(Effect.P, 189, Amber);
            else
            {
                auto P = Project(Effect.P + V(0, 0, 10));
                if (P.Z > 0 && P.Y > .16 * H && P.Y < .86 * H)
                {
                    Circle(Effect.P, 76, 0xc33224);
                    const float X=FMath::Clamp(float(P.X/W),.115f,.885f),Y=float(P.Y/H);
                    const int SealColor=Effect.Connected ? Mint : 0xff806e;
                    Bar(X-.097f,Y-.033f,.194f,.066f,Pig(SealColor));
                    Bar(X-.094f,Y-.029f,.188f,.058f,BG);
                    Label(Effect.Connected ? TEXT("承認済") : TEXT("要再提出"), X, Y-.024f, .98f, SealColor,.174f);
                }
            }
        }
        if (CallState == 2 && Responder == 0)
            Circle(Door(CallBay), 102, ReadyToKnock() ? Mint : Amber);
    }
    if (bHandheld && Mode == 1)
    {
        Bar(.02f, .018f, .255f, .067f, BG);
        Bar(.02f, .018f, .004f, .067f, Pig(Mint));
        if (HandheldMeter.HasRecent())
        {
            Label(FString::Printf(TEXT("%.1f FPS"), HandheldMeter.RecentFPS()), .088f, .030f, 1.02f, Snow, .118f);
            Label(FString::Printf(TEXT("%.1f ms"), HandheldMeter.RecentMs()), .211f, .030f, 1.02f, Mint, .112f);
        }
        else
            Label(TEXT("FPS 計測中"), .148f, .030f, 1.02f, Snow, .235f);
    }
    Bar(.02f, .896f, .37f, .077f, BG);
    const bool HandheldHints = bHandheld && Mode == 1 && Pad && User.Wait <= 0;
    if (HandheldHints)
    {
        // 残り秒数を A の横にまとめ、照準や部屋名に重ならない位置に表示する。
        Label(FString::Printf(TEXT("%s    HP %d"), WardNames[User.Portrait], int(User.HP)),
              User.Job ? .11f : .205f, .91f, 1.18f, Amber, User.Job ? .17f : .35f);
        auto Hint = [&](float X, const FString &Text, int Color, bool Active) {
            Bar(X, .896f, .108f, .077f, BG);
            if (Active)
                Bar(X, .967f, .108f, .006f, Pig(Color));
            Label(Text, X + .054f, .912f, .99f, Color, .098f);
        };
        const bool Blocked = Patrol.Quiet() || User.Quilt.Visible();
        Hint(.439f, Blocked ? TEXT("攻撃停止") : AutoFire ? TEXT("自動攻撃") : TEXT("RT 攻撃"),
             Blocked ? Steel : Snow, !Blocked && (AutoFire || PlayerOwner->IsInputKeyDown(EKeys::Gamepad_RightTrigger)));
        if (User.Power > 0)
            Hint(.551f, FString::Printf(TEXT("A %.1f秒"), FMath::CeilToInt(User.Power * 10.f) / 10.), Steel, false);
        else if (Blocked)
            Hint(.551f, TEXT("A 待機"), Steel, false);
        else
            Hint(.551f, TEXT("A 必殺技"), Mint, true);
        if (Responder == 0 && ReadyToKnock())
            Hint(.663f, TEXT("X ノック"), Amber, true);
        else
            Hint(.663f, TEXT("Y 視点"), Snow, ShoulderView);
    }
    else
        Label(FString::Printf(TEXT("%s    HP %d    %s  %s"), WardNames[User.Portrait], int(User.HP),
                              Pad ? TEXT("A") : *KeyName(6),
                              User.Power > 0 ? *FString::Printf(TEXT("%.1f"), User.Power) : TEXT("READY")),
              .205f, .91f, 1.08f, Amber);
    if (!CaptureOff && FParse::Param(FCommandLine::Get(), TEXT("WardCaptureActive")))
        Label(TEXT("顔入力   F8 停止"), .88, .032, .8, Amber);
    if (!CaptureOff && FParse::Param(FCommandLine::Get(), TEXT("WardSpeechPreview")))
        Label(TEXT("音声連動   F8 停止"), .88, .032, .8, Amber);
    if (HitClock > 0 && Mode == 1 && !Options[19])
    {
        double Angle = FMath::DegreesToRadians(LastAngle - (ShoulderView ? LookYaw : 0));
        for (int k = -6; k <= 6; k++)
        {
            double A = Angle + .055 * k;
            DrawLine(W * .5 + H * .16 * FMath::Sin(A), H * .5 - H * .16 * FMath::Cos(A),
                     W * .5 + H * .16 * FMath::Sin(A + .055), H * .5 - H * .16 * FMath::Cos(A + .055),
                     Pig(PatientColor), 4 * U);
        }
    }
    if (Mode == 1)
    {
        for (int k = 0; k < 32; k++)
        {
            double A = k * PI / 16;
            DrawLine(W * .412 + 17 * U * FMath::Sin(A), H * .934 - 17 * U * FMath::Cos(A),
                     W * .412 + 17 * U * FMath::Sin(A + .1964), H * .934 - 17 * U * FMath::Cos(A + .1964),
                     Pig(k < 32 * (1. - User.Power / 6.) ? Amber : Ink), 3 * U);
        }
    }
    for (int k = 0; k < 6; k++)
    {
        auto Pin = Project(Door(k) + V(0, 0, ShoulderView ? 250 : 102));
        bool Alert = CallState && k == CallBay;
        if (Pin.Z > 0 && Pin.X > .05 * W && Pin.X < .95 * W && Pin.Y > H * .17 && Pin.Y < H * .83)
        {
            Bar(Pin.X / W - .039f, Pin.Y / H, .078f, .046f, BG);
            Label(FString::Printf(TEXT("%d号室"), 301 + k), Pin.X / W, Pin.Y / H + .006f, .79f, Alert ? Coral : Snow);
        }
    }
    if (Mode==1 && Patrol.Active())
    {
        Bar(.248f,.107f,.504f,.069f,BG);
        const int Lamp=Patrol.Warning()?Amber:Mint;
        Bar(.248f,.107f,.006f,.069f,Pig(Lamp));
        Bar(.746f,.107f,.006f,.069f,Pig(Lamp));
        Label(Patrol.Warning() ? TEXT("院長が来るぞ！") : TEXT("巡回中…　全員、知らん顔"),.5f,.119f,.97f,Lamp,.48f);
        const float Remaining=float(Patrol.Remaining()/(Patrol.Warning()?WardPatrol::WarningSeconds:WardPatrol::QuietSeconds));
        Bar(.248f,.173f,.504f*Remaining,.004f,Pig(Lamp));
    }
    else if (CallState && Mode == 1)
    {
        Bar(.20, .107, .60, .067, BG);
        FString Hint = CallState == 1 ? TEXT("消灯後の密会！？  ２人が病室へ移動中")
                       : Responder == 0
                           ? (ReadyToKnock() ? (Pad ? TEXT("X  ノック！") : KeyName(8) + TEXT("  ノック！"))
                                             : TEXT("入口でノックすると医療 ＋1"))
                           : TEXT("密会中！  看護師が止めに向かう！");
        Label(FString::Printf(TEXT("%d号室    %s    %d秒"), 301 + CallBay, *Hint, FMath::CeilToInt(CallTime)), .5, .121,
              .94, Amber);
        V Delta = Door(CallBay) - User.P;
        V Rel = R(0, ShoulderView ? -LookYaw : 0, 0).RotateVector(Delta);
        FVector2D Tip = FVector2D(Rel.Y, -Rel.X).GetSafeNormal();
        FVector2D BasePt(W * .5, H * .5), Arrow = BasePt + Tip * H * .19;
        for (int K : {-1, 1})
            DrawLine(Arrow.X, Arrow.Y, Arrow.X - U * (Tip.X * 20 + K * Tip.Y * 10),
                     Arrow.Y - U * (Tip.Y * 20 - K * Tip.X * 10), Pig(Amber), U * 5);
    }
    else if (NoticeTime > 0 && Mode == 1)
    {
        Bar(.26, .11, .48, .06, BG);
        Label(Notice, .5, .12, 1., Amber);
    }
    if (Mode == 1 && Flash > 0 && !CallState && !Patrol.Active() && !Options[19])
        Label(Callout, .5, .22, 1.12, Amber);
    if (Mode == 1)
    {
        if (User.Job && User.Wait<=0)
        {
            // 医療チームの LT は携帯表示では HP の右半分に収める。
            if (!HandheldHints)
                Bar(.46f,.896f,.278f,.077f,BG);
            const auto &Guard=User.Quilt;
            const FString Status=Patrol.Quiet() ? FString(TEXT("巡回中")) : Guard.Impact>0. ? FString(TEXT("成功！")) :
                Guard.Active() ? FString(TEXT("構え")) : Guard.Cooldown>0. ? FString::Printf(TEXT("%.1f"),Guard.Cooldown) :
                User.Safe>0 ? FString(TEXT("無敵中")) : (User.Windup>0 || User.Dash>0) ? FString(TEXT("突進中")) :
                FString(TEXT("READY"));
            Label(FString::Printf(TEXT("%s  布団返し  %s"),Pad ? TEXT("LT") : *KeyName(10),*Status),
                  HandheldHints ? .295f : .599f, .911f, .88f, Guard.Visible() ? Amber : Mint,
                  HandheldHints ? .18f : .259f);
        }
        int Here = Bay(User.P);
        Label(Here < 0 ? FString(RoundArena?TEXT("談話室"):TEXT("中央ホール")) : FString::Printf(TEXT("%d号室"), 301 + Here), .87, .92, .9,
              Amber);
    }
    if (User.Wait > 0)
    {
        Label(FString::Printf(TEXT("復帰まで %.1f秒"), User.Wait), .5f, .43f, 1.5f);
        Label(FString::Printf(TEXT("復帰時の必殺技待ち %.1f秒"),FMath::Max(0.f,User.Power-User.Wait)),.5f,.49f,.83f,Amber);
    }
    else if (User.Safe > 0 && Mode == 1)
        Label(FString::Printf(TEXT("無敵 %.1f秒"), User.Safe), .5, .82, .96, Amber);
    if (Mode == 3)
        DrawSettings();
    else if (Mode == 2)
    {
        Bar(.22, .213, .56, .563, BG);
        if(Highlights && Highlights->Film.Ready())
        {
            Bar(.22f,.79f,.56f,.072f,BG);
            Label(FString::Printf(TEXT("%s 珍プレー再生　%s"),Pad ? TEXT("X") : TEXT("V"),Highlights->Caption()),
                  .5f,.802f,.87f,Mint,.53f);
        }
        Label(FString::Printf(TEXT("対戦コード %04d     最長連続得点   患者 %d   医療 %d"), MatchCode, BestRun[0],
                              BestRun[1]),
              .5, .233, .73);
        Label(Points[User.Side] < Points[1 - User.Side] ? TEXT("ヒント  壁の角を使い、突進を横へ避けよう")
              : User.Knocks                             ? TEXT("今夜の名場面  ノックで一件落着！")
              : User.HP == 100 && !User.Wait            ? TEXT("余裕のフィニッシュ！")
                                                        : TEXT("消灯時間、延長決定！"),
              .5, .707, .81, Amber);
        Label(WardOutcome(Points[User.Side],Points[1-User.Side]),
              .5, .282, 1.75, Amber);
        Label(FString::Printf(TEXT("自分の記録     KO  %d     ノック成功  %d"), User.KOs, User.Knocks), .5, .385, 1.01);
        for (int i = 0; i < 6; i++)
            Label(FString::Printf(TEXT("%s  %d KO"), WardNames[People[i].Portrait], People[i].KOs), i < 3 ? .38 : .62,
                  .459 + .045 * (i % 3), .8, People[i].Side ? StaffColor : PatientColor);
        Label(Pad ? TEXT("A 再戦    LB 同じ乱数    B 役変更    BACK 終了") : TEXT("ENTER 再戦    R 同じ乱数    B 役変更    ESC 終了"), .5,
              .647, .97, Amber);
        if (bHandheld && HandheldMeter.FrameCount() > 0)
        {
            FString Tail = TEXT("P99  --");
            if (HandheldMeter.HasP99())
                Tail = FString::Printf(TEXT("P99  %s%.0f ms"), HandheldMeter.P99Clipped() ? TEXT(">") : TEXT(""),
                                       HandheldMeter.P99Ms());
            // 下部に珍プレー再生の案内があるときは、スコアと結果の間に置く。
            const float StatsY = Highlights && Highlights->Film.Ready() ? .118f : .785f;
            Bar(.22f, StatsY, .56f, .073f, BG);
            Label(FString::Printf(TEXT("平均  %.1f FPS      %s"), HandheldMeter.RoundFPS(), *Tail),
                  .5f, StatsY + .013f, 1.04f, Mint, .535f);
        }
    }
}
#include "QA.inl"
#include "ComedyQA.inl"
#include "Series.inl"
#include "Matrix.inl"
#include "WardPoseData.h"
#include "VisualQA.inl"
#include "FacilityQA.inl"
#include "HandQA.inl"
void AWardHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || !PlayerOwner) return;
    if (!Room)
        Build();
    if(FParse::Param(FCommandLine::Get(),TEXT("WardProfile"))){
        static int Frame=0;
        Test=true;
        if(Frame==0){
            Lead=3;
            BeginRound(1);
            Dividers->SetActorHiddenInGame(true);
            Ceiling->SetActorHiddenInGame(true);
        }
        int Stage=Frame/32;
        if(Stage>9){FPlatformMisc::RequestExit(false);return;}
        Time+=1.f/30;
        if(Stage>=7){
            if(Frame==224){
                BeginRound(0);
                NextCall=-1;
                for(auto& P:People){P.Power=6;P.Fire=10;}
                for(int K=0;K<3;K++)Damage(3,K,120,V(0,-1,0));
                Cam->GetCameraComponent()->SetFieldOfView(89);
            }
            Play(.05f);
            Cam->SetActorLocationAndRotation(V(-494,-410,944),R(-62,0,0));
            Show();
            if(Frame%32==10)FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Inspection%d.png"),Stage),true,false);
            Frame++;
            return;
        }
        for(int i=0;i<6;i++){
            auto &Person=People[i];
            const bool Visible= i==0 || i==(Stage==4?3:1);
            Person.Body->SetActorHiddenInGame(!Visible);
            if(!Visible)continue;
            const double Yaw=Stage==0?90.:Stage==1?135.:Stage==2?225.:Stage==3?-90.:Stage==4?0.:180.;
            Person.Body->SetActorLocationAndRotation(V(460,i?-27:27,Stage<5?(i==1?-14:0):0),R(0,Yaw,0));
            const R Still=R::ZeroRotator;
            AnimateFace(i,&Still);
            for(int k=0;k<2;k++)Person.Elbows[k]->SetRelativeRotation(R(Stage==6?120.:0.,0,0));
            Person.SkinArms();
        }
        Cam->GetCameraComponent()->SetFieldOfView(Stage<5?28:52);
        Cam->SetActorLocationAndRotation(V(246,0,Stage<5?150:117),R::ZeroRotator);
        if(Frame%32==28)FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Inspection%d.png"),Stage),true,false);
        Frame++;
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("WardVisualQA")))
    {
        DrawVisualQA();
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("WardEnvironmentQA")))
    {
        DrawEnvironmentQA();
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("WardFacilityQA")))
    {
        DrawFacilityQA();
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("WardHandQA")))
    {
        DrawHandQA();
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("WardPoseQA")))
    {
        DrawPoseQA();
        return;
    }
    float Dt = FMath::Min(.05f, GetWorld()->GetDeltaSeconds()), Old = Time;
    if (FParse::Param(FCommandLine::Get(), TEXT("WardMatrix")))
    {
        MatrixStep();
        return;
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("WardSeries")))
    {
        SeriesStep();
        return;
    }
    const bool Benchmark = FParse::Param(FCommandLine::Get(), TEXT("WardBench"));
    if (Test && !Benchmark && Time > 44.f)
    {
        DrawComedyQA();
        return;
    }
    if (Benchmark)
    {
        static int Step = 0;
        static FString Metrics = TEXT("Frame,FrameMs,GpuMs,Width,Height\n");
        static double Tick = FPlatformTime::Seconds();
        double Now = FPlatformTime::Seconds();
        if (Step == 0)
        {
            Test = true;
            Lead = 3;
            BeginRound(0);
            NextCall = -1;
        }
        if (Step >= 45)
            Metrics +=
                FString::Printf(TEXT("%d,%.5f,%.5f,%d,%d\n"), Step, (Now - Tick) * 1000.,
                                FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), Canvas->SizeX, Canvas->SizeY);
        Tick = Now;
        Dt = 1.f / 60;
        if (++Step == 285)
        {
            FFileHelper::SaveStringToFile(Metrics, *(FPaths::ProjectSavedDir() / TEXT("Bench.csv")));
            FPlatformMisc::RequestExit(false);
        }
    }
    if (Mode != 3 || Test)
        Time += Dt;
    auto Press = [this](FKey K) { return PlayerOwner->WasInputKeyJustPressed(K); };
    for (FKey Key :
         {EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right,
          EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left,
          EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_Special_Right, EKeys::Gamepad_RightTrigger,
          EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_Special_Left})
        if (Press(Key))
        {
            Pad = true;
            InputMethodKnown = true;
        }
    if (bHandheld && Mode == 1)
    {
        // ボタンを押さずスティックで操作を再開した時も案内を戻す。
        auto Axis = [this](FKey Key) { return PlayerOwner->GetInputAnalogKeyState(Key); };
        if (!Pad && WardHandheld::StickActive(Axis(EKeys::Gamepad_LeftX), Axis(EKeys::Gamepad_LeftY),
                                              Axis(EKeys::Gamepad_RightX), Axis(EKeys::Gamepad_RightY),
                                              ShoulderView, .05 * Options[11]))
        {
            Pad = true;
            InputMethodKnown = true;
        }
        for (FKey Key : Bound)
            if (Press(Key))
            {
                Pad = false;
                InputMethodKnown = true;
            }
    }
    for (FKey Key : {EKeys::Tab, EKeys::SpaceBar, EKeys::Enter, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four,
                     EKeys::Left, EKeys::Right, EKeys::P, EKeys::W, EKeys::LeftMouseButton, EKeys::V, Bound[10]})
        if (Press(Key))
        {
            Pad = false;
            InputMethodKnown = true;
        }
    if (Press(EKeys::F8) && !CaptureOff)
    {
        FString Path;
        FParse::Value(FCommandLine::Get(), TEXT("WardFace="), Path);
        if (FPaths::GetCleanFilename(Path) == TEXT("current.ward") &&
            FPaths::GetCleanFilename(FPaths::GetPath(Path)).StartsWith(TEXT("WardFace-")))
        {
            FFileHelper::SaveStringToFile(TEXT("stop"), *FPaths::ChangeExtension(Path, TEXT("stop")));
            CaptureOff = true;
        }
    }
    // Opening a settings menu consumes the triggering key, so it cannot also start a fight.
    const bool SettingsKey = Press(EKeys::P) || Press(EKeys::Gamepad_Special_Right);
    if (!Test && !Mode && !TitleSettings && SettingsKey)
    {
        TitleSettings = true;
        Show();
        return;
    }
    if (!Test && (Mode == 3 || TitleSettings))
    {
        if (EditKeys)
        {
            if (!Choosing && (Press(EKeys::Tab) || Press(EKeys::Escape) || SettingsKey))
            {
                EditKeys = false;
                KeyMessage.Empty();
            }
            else
                ChangeKeys();
            Show();
            return;
        }
        if (Press(EKeys::Tab))
        {
            EditKeys = true;
            KeyMessage.Empty();
            Show();
            return;
        }
        if (TitleSettings)
        {
            if (SettingsKey || Press(EKeys::Escape) || Press(EKeys::Gamepad_FaceButton_Right))
                TitleSettings = false;
            else
                Settings();
            Show();
            return;
        }
    }
    bool RestoreResultView=false;
    bool ExitKey = Press(EKeys::Escape);
    if (!Test && Mode==2 && Highlights && Highlights->Film.Ready())
    {
        const bool ReplayKey=Press(EKeys::V) || Press(EKeys::Gamepad_FaceButton_Left);
        if(ViewingMoment() && (ReplayKey || ExitKey || Press(EKeys::B) ||
            Press(EKeys::Gamepad_FaceButton_Right) || Press(EKeys::Gamepad_Special_Left)))
        {
            ToggleMoment();
            ExitKey=false;
            // 戻る操作で同時にタイトル遷移や終了が起きないようにする。
            RestoreResultView=true;
        }
        else if(ReplayKey && !ViewingMoment()) ToggleMoment();
        if(ViewingMoment())
        {
            StepMoment(Dt);
            if(ViewingMoment()) { Show(); return; }
        }
    }
    if (!Test && !RestoreResultView && Mode != 1 && (ExitKey || Press(EKeys::Gamepad_Special_Left)))
    {
        UKismetSystemLibrary::QuitGame(this,PlayerOwner,EQuitPreference::Quit,false);
        return;
    }
    if (!Mode)
    {
        for (int I = 0; I < (Lineup ? 4 : 3); I++)
        {
            People[I].Body->SetActorLocationAndRotation(
                {463., Lineup ? (I - 1.5) * 68. : (I - 1) * 76., .28 * FMath::Sin(Time * 2 + I)},
                R(0, 180 + (I - (Lineup ? 1.5 : 1.)) * 7, 0));
            for (int K = 0; K < 2; K++)
            {
                People[I].Arms[K]->SetRelativeRotation(R(2 * FMath::Sin(Time * 2 + I), 0, K ? -6 : 6));
                People[I].Elbows[K]->SetRelativeRotation(R(6, 0, 0));
            }
        }
        for (int j = 0; j < (Lineup ? 4 : 3); j++)
            People[j].SkinArms();
        Cam->GetCameraComponent()->SetFieldOfView(Lineup ? 57 : 47);
        Cam->SetActorLocationAndRotation({Lineup ? 184. : 151., 0, Lineup ? 153. : 151.},
                                         R(Lineup ? -1.8 : -2.5, 0, 0));
        if (Press(EKeys::Tab) || Press(EKeys::Gamepad_FaceButton_Top) || (Test && Old < 2 && Time >= 2))
        {
            Lineup = !Lineup;
            Cursor = 0;
            RefreshCast();
        }
        int CountChoices = Lineup ? 4 : 3;
        if (Press(EKeys::Left) || Press(EKeys::Gamepad_DPad_Left))
            Cursor = (Cursor + CountChoices - 1) % CountChoices;
        if (Press(EKeys::Right) || Press(EKeys::Gamepad_DPad_Right))
            Cursor = (Cursor + 1) % CountChoices;
        int Selected = (Press(EKeys::Enter) || Press(EKeys::Gamepad_FaceButton_Bottom)) ? Cursor
                       : Lineup && Press(EKeys::Four)                                   ? 3
                       : Press(EKeys::One) || (Test && Time > 5)                        ? 0
                       : Press(EKeys::Two)                                              ? 1
                       : Press(EKeys::Three)                                            ? 2
                                                                                        : -1;
        if (Selected >= 0)
        {
            Lead = Test ? 3 : Lineup ? Selected : 0;
            BeginRound(Lineup ? 0 : Selected);
        }
    }
    else
    {
        if ((Press(EKeys::P) || Press(EKeys::Gamepad_Special_Right) || ExitKey) && Mode != 2)
            Mode = Mode == 3 ? 1 : 3;
        if (Mode == 3)
            Settings();
        if (Mode == 2 && (Press(EKeys::R) || Press(EKeys::Gamepad_LeftShoulder)))
        {
            ReplaySeed = true;
            BeginRound(Choice);
        }
        if (Mode == 2 && (Press(EKeys::Enter) || Press(EKeys::Gamepad_FaceButton_Bottom)))
            BeginRound(Choice);
        if (Mode == 1)
        {
            QuiltPressed=!Test && (Press(Bound[10]) || Press(EKeys::Gamepad_LeftTrigger));
            AdvanceMatch(Test ? Dt : GetWorld()->GetDeltaSeconds());
            RecordMoment();
        }
        Shake = FMath::Max(0.f, Shake - Dt);
        auto P = People[0].P;
        if ((Press(Bound[9]) || Press(EKeys::Gamepad_FaceButton_Top)) && Mode == 1)
            ShoulderView = !ShoulderView;
        if (Test)
            ShoulderView = (Time > 11.2f && Time < 16.9f) || (Time > 20 && Time < 26);
        if (ShoulderView)
        {
            if (Mode == 1)
            {
                float RX = PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_RightX) + float(Press(EKeys::Right)) -
                           float(Press(EKeys::Left));
                if (PlayerOwner->IsInputKeyDown(EKeys::Right))
                    RX = 1;
                if (PlayerOwner->IsInputKeyDown(EKeys::Left))
                    RX = -1;
                float RY = PlayerOwner->GetInputAnalogKeyState(EKeys::Gamepad_RightY);
                if (FMath::Abs(RX) > .05 * Options[11])
                {
                    LookYaw += RX * Dt * 182;
                    ManualHold = 1;
                }
                if (FMath::Abs(RY) > .05 * Options[11])
                    CamPitch = FMath::Clamp(CamPitch + RY * (Options[13] ? -1 : 1) * Dt * 82, -20.f, 20.f);
                ManualHold -= Dt;
            }
            if (People[0].Wait <= 0 && Mode == 1 && ManualHold <= 0 && TurnRate > 0)
                LookYaw = FMath::FixedTurn(LookYaw, float(People[0].Body->GetActorRotation().Yaw), Dt * TurnRate);
            R AimCamera(0, LookYaw, 0);
            V Eye = BehindPlayer(P,AimCamera,ShoulderSide,Dt,ArmLength);
            Cam->GetCameraComponent()->SetFieldOfView(ViewFov);
            Cam->SetActorLocationAndRotation(Eye, (P + AimCamera.RotateVector(V(485, 0, 106)) - Eye).Rotation() +
                                                      R(CamPitch, 0, 0));
        }
        else
        {
            Cam->GetCameraComponent()->SetFieldOfView(78 * Zoom);
            Cam->SetActorLocationAndRotation(
                {-756 + P.X * .80f, P.Y * .79f, 725 + Shake * 55 * ShakeLevel * (Options[19] ? 0.f : 1.f) * FMath::Sin(Time * 63)}, R(-39, 0, 0));
        }
        if (!RestoreResultView && Mode > 1 && (Press(EKeys::B) || Press(EKeys::Gamepad_FaceButton_Right)))
        {
            BeginRound(0);
            EndCall(-1);
            ShoulderView = false;
            Lounge->SetActorHiddenInGame(true);
            Mode = 0;
            for (int I = 0; I < 3; I++)
            {
                Lineup = false;
                Cursor = 0;
                Make(I, I);
                People[I + 3].Body->Destroy();
                People[I + 3].Body = nullptr;
            }
        }
    }
    if (Mode)
    {
        for (int i = 0; i < 6; i++)
        {
            auto &Actor = People[i];
            V Eye = Cam->GetActorLocation();
            bool Obscures = ShoulderView && CameraOverlap(Actor.P,Eye,i==0,ArmLength);
            Actor.Body->SetActorHiddenInGame(Private(i) || Obscures);
        }
    }
    Dividers->SetActorHiddenInGame(!Mode);
    Dividers->SetActorScale3D(V(1, 1, ShoulderView ? 1 : .23));
    for (int J = 0; J < (Mode ? 6 : Lineup ? 4 : 3); J++)
        AnimateFace(J);
    Ceiling->SetActorHiddenInGame(!Mode || !ShoulderView);
    // 対戦中だけ診察室の自動扉を動かす。病室のノック、カーテン、当たり判定には干渉しない。
    if (Mode==1 && ShoulderView && ExamDoor.Step(People[0].P.X,People[0].P.Y,Dt,Options[19]!=0))
        for (int Index=0; Index<2; ++Index)
            if (ExamLeaves[Index])
                ExamLeaves[Index]->SetRelativeLocation(V(WardCorridor::ExamX,
                    WardCorridor::ExamY+(Index?1.:-1.)*ExamDoor.Offset(),0));
    UpdateAtmosphere();
    // シミュレーションの刻み幅とは別に、連続する HUD 描画の間隔を測る。
    if (bHandheld)
        HandheldMeter.Step(Mode, FPlatformTime::Seconds());
    Show();
    if (LastDrawnMode != Mode)
    {
        if (LastDrawnMode >= 0 && (LastDrawnMode == 0 || Mode == 0))
            TransitionFade = .22f;
        LastDrawnMode = Mode;
    }
    if (!Test && !Options[19] && TransitionFade > 0)
        DrawRect(FLinearColor(0,0,0,.32f * TransitionFade / .22f),0,0,Canvas->SizeX,Canvas->SizeY);
    TransitionFade = FMath::Max(0.f, TransitionFade - Dt);
    if (Test && !Benchmark)
    {
        if (Old < 10.3f && Time >= 10.3f)
            EditKeys = true;
        if (Old < 10.6f && Time >= 10.6f)
            FScreenshotRequest::RequestScreenshot(TEXT("Keys.png"), true, false);
        if (Old < 10.8f && Time >= 10.8f)
            EditKeys = false;
        if (Old < 4.5f && Time >= 4.5f)
        {
            Lead = 3;
            RecordQA();
            BeginRound(0);
        }
        for (int T : {1, 3, 4, 6, 7, 8, 9, 12, 13, 14, 15, 16, 19, 22, 24, 25, 42})
            if (Old < T && Time >= T)
                FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Ward%d.png"), T), true, false);
        if (Old < 9.5f && Time >= 9.5f)
            Mode = 3;
        if (Old < 10 && Time >= 10)
            FScreenshotRequest::RequestScreenshot(TEXT("Settings.png"), true, false);
        if (Old < 11 && Time >= 11)
            BeginRound(1);
        if (Old < 17 && Time >= 17)
            BeginRound(2);
        // 同フレームで時刻指定のスクリーンショットを上書きしない。
        if (CallState == 2 && Mode == 1 && !HasCallShot && !FScreenshotRequest::IsScreenshotRequested())
        {
            HasCallShot = true;
            FScreenshotRequest::RequestScreenshot(TEXT("Curtain.png"), true, false);
        }
    }
}
