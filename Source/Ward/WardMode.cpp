#include "WardMode.h"
#include "Misc/FileHelper.h"
#include "WardSeam.h"
#include "WardPortrait.h"
#include "WardCamera.h"
#include "WardScalp.h"
#include "WardApparel.h"
#include "WardBadge.h"
#include "WardFabric.h"
#include "WardShoulder.h"
#include "WardExpression.h"
#include "WardInterior.h"
#include "WardScan.h"
#include "WardFaceLOD.h"
#include "WardTorsoLOD.h"
#include "WardHandData.h"
#include "WardBodyData.h"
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
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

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
    UProceduralMeshComponent *Finish(AActor *Owner, USceneComponent *Parent, int Job, const FWardSurface *FarPanel=nullptr)
    {
        auto Mesh = NewObject<UProceduralMeshComponent>(Owner);
        Mesh->SetupAttachment(Parent);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        // 予備モデルだけ表裏の写真を2回サンプルする。未生成の旧環境でも従来素材に戻せる。
        auto BlendMaterial = !PortraitMaterial && BlendUV.Num() ? LoadObject<UMaterialInterface>(
            nullptr, *FString::Printf(TEXT("/Game/Real/M_WardFallbackV1_%d.M_WardFallbackV1_%d"),Job,Job)) : nullptr;
        if (PortraitMaterial)
        {
            Mesh->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,UV,BlendUV,FrontUV,SideUV,Tint,
                                                TArray<FProcMeshTangent>(),false,false);
            Mesh->SetMaterial(0,PortraitMaterial);
        }
        else if (BlendMaterial)
        {
            Mesh->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,UV,BlendUV,{}, {},Tint,
                                                TArray<FProcMeshTangent>(),false,false);
            Mesh->SetMaterial(0,BlendMaterial);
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
        if (FarPanel)
        {
            // 同じマテリアルを使用し、登録前に非表示にして2面の重なりを防ぐ。
            Mesh->CreateMeshSection_LinearColor(1,FarPanel->Vertices,FarPanel->Indices,FarPanel->Normals,
                                                FarPanel->UV,FarPanel->Tint,TArray<FProcMeshTangent>(),false,false);
            Mesh->SetMaterial(1,Mesh->GetMaterial(0));
            Mesh->SetMeshSectionVisible(1,false);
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
    const bool Square=ID==0 || ID==2;
    const double Column=WardPortrait::Limit(Row,3.,129.);
    const int Index=FMath::Clamp(int(Column),3,128);
    // 耳の終端でスキャン幅が急変しても、うなじの髪が段違いにならないようにする。
    auto Sample=[&](int I)
    {
        const auto &Strip=Portraits[ID][I];
        double Center=.5*(Strip[3]+Strip[4]);
        double Radius=.5*(Strip[4]-Strip[3]);
        if (ID==1)
        {
            const double Fade=WardPortrait::Ease(38.,63.,I);
            Center+=(1320.-Center)*Fade;
            Radius+=(164.-38.*WardPortrait::Ease(63.,97.,I)-Radius)*Fade;
        }
        const double U=Center+FMath::Clamp(Side,-.965,.965)*Radius;
        return FVector2D(U/(Square?1254.:1774.),(Strip[0]+.5)/(Square?1254.:887.));
    };
    return Sample(Index)*(1.-(Column-Index))+Sample(Index+1)*(Column-Index);
}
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
                    double Scale, FContender *Rigged = nullptr, V Elbow = V::ZeroVector)
{
    const double Center = Job == 2 ? 326 : Job == 1 ? 343 : 340;
    const int Cols = Section == 0 ? 25 : WardApparel::LimbColumns;
    const bool SockPreview=Section>=3 && Rigged && FParse::Param(FCommandLine::Get(),TEXT("WardVisualQA")) &&
                           FParse::Param(FCommandLine::Get(),TEXT("WardSockPreview"));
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
        FWardSurface Surface, Cuff;
        Surface.PortraitMaterial=PortraitMaterial;
        for (const auto &Row : Anatomy)
        {
            if (Row[0] != Job || Row[1] != Section || Row[2] < Lo || Row[2] > Hi)
                continue;
            double Y = Row[2], L = Row[3 + 2 * Back], H = Row[4 + 2 * Back];
            double Middle = Center - (Row[3] + Row[4]) * .5;
            double Width = (Row[4] - Row[3]) * .5;
            double Depth = Width, Shift = 0;
            if (!Section)
            {
                Depth = FMath::Min(87., Width * .76);
                if (!Lo && Y < 158.)
                {
                    const double Jaw = FMath::Clamp((Y - 105.) / 53., 0., 1.);
                    Shift = 6 + Jaw * 17;
                    Depth = Y > 100. ? 86. - Jaw * 19. : FMath::Min(88., Width * 1.36);
                }
                else if (!Lo && Y < 225.)
                {
                    // 顎を引く動きでうなじまで前に引っ張らないよう、前後を独立して補間する。
                    // 158行では顎先90・後頭部-44。喉の太さは各制服の180行の半幅に合わせる。
                    const double Throat = Job==0 ? 36. : Job==1 ? 33.5 : 40.;
                    const double Chin = FMath::Lerp(90.,Throat-1.,FMath::SmoothStep(161.,195.,Y));
                    const double Nape = FMath::Lerp(44.,Throat+4.,FMath::SmoothStep(158.,192.,Y));
                    const double ToChest = FMath::SmoothStep(194.,224.,Y);
                    Shift = .5*(Chin-Nape)*(1.-ToChest);
                    Depth = FMath::Lerp(.5*(Chin+Nape),Depth,ToChest);
                }
            }
            else if (Section >= 3)
            {
                Depth = Width * 1.12;
                if (Y > 1150)
                {
                    double Shoe = FMath::SmoothStep(1150.,1210.,Y);
                    Depth += Shoe * 56;
                    Shift = Shoe * 44;
                }
            }
            else
                Depth = WardBody::WristDepth(Y, Width);
            if (!Section && Lo > 0 && Y < 225)
            {
                double T = FMath::SmoothStep(200., 217., Y);
                Middle *= T;
                Width = WardSeam::CollarWidth(Job,WardSeam::Width(Portrait),Y);
                Depth = FMath::Lerp(30., Depth, T);
                Shift = -6 * (1 - T);
            }
            double Breadth=Section ? WardBody::Select(WardBody::Breadths,Portrait) :
                                     WardBody::TorsoBreadth(Portrait,Y);
            Middle*=Breadth;
            Width*=Breadth;
            if(!Section) Depth*=WardBody::TorsoDepth(Portrait,Y);
            else if(Section<3) Width*=WardBody::HandWidth(Portrait,Y);
            if (Section==1 || Section==2)
                WardShoulder::Fit(Section,Y,Breadth,Middle,Width,Depth);
            const auto Pad=WardScan::Inset(Job,Section,Row[2],Back!=0);
            const double Edge=FMath::Min(6.,(H-L)*.32);
            const double U0=L+Edge+Pad.Left, U1=H-Edge-Pad.Right;
            double OtherU0=0., OtherU1=0.;
            if (!Section && !Lo)
            {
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
                    double Nose = FMath::Exp(-FMath::Square((Y - 125) / 19.) - FMath::Square(S / .145));
                    double Brow = FMath::Exp(-FMath::Square((Y - 87) / 13.));
                    X += 14 * Nose + 3 * Brow;
                }

                double AcrossBody = Middle + Width * S;
                if (PortraitMaterial)
                    WardPortrait::Fit(Portrait,Job,Y,C,S,X,AcrossBody);
                V Position = V(X, AcrossBody, 1231 - Y) * Scale;
                Surface.Vertices.Add(Position - Pivot);
                if(SockPreview && WardSeam::SockRow(Job,Row[2]))
                {
                    // 靴下の試着。膝の回転へ直接追従させ、足首以外には新しい面を作らない。
                    // 前後パネルの端は同じ高さ・同じ半径を使い、足の両側で縫い合わせる。
                    const double Radius=Row[2]==WardSeam::AnkleCenter[Job]?.115:.065;
                    const V Outward=V(C,S*Depth/FMath::Max(1.,Width),0.).GetSafeNormal();
                    Cuff.Vertices.Add(Position-Elbow+Outward*Radius);
                    Cuff.Normals.Add(Outward);
                    Cuff.UV.Add({double(I)/Cols,(Y-WardSeam::AnkleCenter[Job]+5.)*.1});
                }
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
                    if (!Lo)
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
                    }
                    if (PortraitMaterial)
                    {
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
                        BaseTint.B=float(Photo.Head);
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
                if (!Section && Lo==200 && Y==200)
                {
                    const auto Tex=WardSeam::Sample(Job,Back!=0,S);
                    Surface.UV.Add({Tex.U,Tex.V});
                }
                else
                    Surface.UV.Add({((U0+U1)*.5+(Back ? TextureSide : -TextureSide)*(U1-U0)*.5)/1254., (Y + .5) / 1254.});
            }
            Surface.Row(Cols + 1);
            if(SockPreview && WardSeam::SockRow(Job,Row[2]))Cuff.Row(Cols+1);
            if(Section>=3 && Row[2]==WardApparel::LastRow[Job])
            {
                // 元の脚の断面は床から約1cm浮く。靴底だけを床まで延ばし、足首と膝の位置を保つ。
                const int Foot=Section-3;
                for(int RingIndex=0;RingIndex<2;++RingIndex)
                {
                    const auto &Band=WardApparel::Sole[Job][Foot][RingIndex];
                    const double Low=(Back?Band.BackLeft:Band.FrontLeft)+
                        WardApparel::Inset(Job,Foot,RingIndex,Back!=0,false);
                    const double High=(Back?Band.BackRight:Band.FrontRight)-
                        WardApparel::Inset(Job,Foot,RingIndex,Back!=0,true);
                    const double Half=FMath::Min(Width,.5*(Band.FrontRight-Band.FrontLeft)*Breadth);
                    const double Radius=Depth-(Width-Half)*1.12;
                    for(int I=0;I<=Cols;++I)
                    {
                        const double Angle=PI*(double(I)/Cols-.5+Back);
                        const double C=FMath::Cos(Angle), S=FMath::Sin(Angle);
                        const V Point(Shift+Radius*C,Middle+Half*S,WardApparel::SoleZ(RingIndex));
                        Surface.Vertices.Add(Point*Scale-Pivot);
                        Surface.Normals.Add(V(C,S*Radius/FMath::Max(1.,Half),0.).GetSafeNormal());
                        Surface.UV.Add({(.5*(Low+High)+.5*(Back?S:-S)*(High-Low))/1254.,(Band.Y+.5)/1254.});
                    }
                    Surface.Row(Cols+1);
                }
            }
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
                // 同じ輪郭の端で片側差分を使うと、前後のパネルで法線が逆方向に傾く。
                // 左右端の接線は楕円の幅によらず前後軸と平行。縦方向は実際の傾きを残す。
                if (Col==0 || Col==Cols)
                    Across=V(WardBody::EdgeTangentX(Col==0,Back!=0),0.,0.);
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
                if (!Lo)
                    Surface.BlendUV.Add(FVector2D(Surface.BlendUV[Offset + Cols / 2]));
                if (PortraitMaterial)
                {
                    const int At=Offset+Cols/2;
                    Surface.FrontUV.Add(FVector2D(Surface.FrontUV[At]));
                    Surface.SideUV.Add(FVector2D(Surface.SideUV[At]));
                    Surface.Tint.Add(FLinearColor(Surface.Tint[At]));
                }
                else Surface.Tint.Add(Lo ? FLinearColor::White : FLinearColor(1,1,1,0));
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
        if(SockPreview && Cuff.Vertices.Num()==3*(Cols+1))
        {
            auto Fabric=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Real/M_WardCurtainV1.M_WardCurtainV1"));
            if(Fabric && Rigged->Knees[Section-3])
            {
                auto Band=Cuff.Finish(Owner,Rigged->Knees[Section-3],Job);
                auto Paint=UMaterialInstanceDynamic::Create(Fabric,Band);
                const int Colors[]={0xc7b8a7,0xc1cdd3,0x302e37};
                Paint->SetVectorParameterValue(TEXT("Paint"),Pig(Colors[Job]));
                Band->SetMaterial(0,Paint);
                Band->SetCastShadow(false);
                ++Rigged->SockHalves;
            }
        }
        FWardSurface FarPanel;
        const bool Compact=Rigged && Rigged->PrepareLowTorso && Section==0 && Lo==200 &&
                           WardTorsoLOD::Build(Surface,Rows,FarPanel);
        // 頭部を一体化した予備モデルでは前身頃の追加分割を行わない。
        if (Job==0 && Section==0 && !Back && Lo==200)
            WardFabric::Fit(Surface,Scale);
        auto Mesh = Surface.Finish(Owner, Parent, Job, Compact ? &FarPanel : nullptr);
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
    C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Shape == 0   ? TEXT("/Engine/BasicShapes/Cube.Cube")
                                                      : Shape == 1 ? TEXT("/Engine/BasicShapes/Sphere.Sphere")
                                                                   : TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetRelativeTransform(FTransform(Rot, P, Size * .01f));
    // 色と発光量を正確に識別し、微小な発光量の差を丸めて共有しない。
    uint32 GlowBits=0;
    FMemory::Memcpy(&GlowBits,&Glow,sizeof(GlowBits));
    const uint64 Key=uint64(uint32(Color)) | (uint64(GlowBits)<<32);
    ++PaintRequests;
    auto &M = Paints.FindOrAdd(Key);
    if (!M)
    {
        M = UMaterialInstanceDynamic::Create(Base, this);
        auto Tint = Pig(Color);
        M->SetVectorParameterValue(TEXT("Paint"), Tint);
        M->SetVectorParameterValue(TEXT("Glow"), Tint * (Glow + .165f));
        M->SetScalarParameterValue(TEXT("Steel"), Color == Steel ? .78f : .03f);
        M->SetScalarParameterValue(TEXT("Finish"), Color == Steel                           ? .31f
                                                   : Color == 0xa4aba0 || Color == 0xabb3a9 ? .27f
                                                                                            : .51f);
    }
    C->SetMaterial(0, M);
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
            Detail->SetCastShadow(Options[15]!=0);
            Detail->SetCullDistance(Options[15]==0?2350.f:0.f);
        }
}
void AWardHUD::ApplyLighting()
{
    for (auto &Light : WardLights)
    {
        float Gain = 1.f;
        FLinearColor Color = Light.Color;
        if (Options[17] == 1)
        {
            Gain = 1.20f;
            Color = FMath::Lerp(Light.Color, FLinearColor(.88f, .94f, 1.f), .34f);
        }
        else if (Options[17] == 2)
        {
            Gain = .55f;
            Color = FMath::Lerp(Light.Color, FLinearColor(1.f, .42f, .30f), .55f);
        }
        else if (Options[17] == 3)
        {
            // A readable low-light preset, not an unannounced gameplay blackout.
            Gain = .27f;
            Color = FMath::Lerp(Light.Color, FLinearColor(.67f, .75f, .92f), .32f);
        }
        Light.Component->SetIntensity(Light.Intensity * Gain);
        Light.Component->SetLightColor(Color);
    }
    for (auto DayRay : DayRays)
        DayRay->SetVisibility(Options[17] == 1);
}
void AWardHUD::UpdateAtmosphere()
{
    bool Cinematic = Options[19] && !Options[16];
    bool Weather = Options[20] && !Options[16];
    if (Torch)
        Torch->SetVisibility(Options[18] && ShoulderView && Mode == 1);
    if (RainMesh)
        RainMesh->SetVisibility(Weather);
    if (DustMesh)
        DustMesh->SetVisibility(Cinematic && Options[15] > 0);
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
    if (Cinematic && Options[15] > 0 && DustMesh)
        for (int I = 0; I < DustOrigins.Num(); ++I)
        {
            double T = Time * .24 + I * .83;
            V P = DustOrigins[I] + V(12*FMath::Sin(T), 8*FMath::Cos(T*.7), 10*FMath::Sin(T*.4));
            DustMesh->UpdateInstanceTransform(I, FTransform(R::ZeroRotator,P,V(.006)),
                                              false,I == DustOrigins.Num()-1,true);
        }
    // A subtle, slow brightness drift; never hard flashing. Reduced mode restores the steady lights.
    if (Cinematic && WardLights.IsValidIndex(DriftLight))
    {
        auto &Light = WardLights[DriftLight];
        float Gain = Options[17]==1 ? 1.20f : Options[17]==2 ? .55f : Options[17]==3 ? .27f : 1.f;
        Light.Component->SetIntensity(Light.Intensity * Gain * float(.97 + .03 * FMath::Sin(Time*.71)));
    }
}
void AWardHUD::Build()
{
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
    auto DropMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real/M_WardDropletV1.M_WardDropletV1"));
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
    Post.bOverride_MotionBlurAmount=true;
    Post.MotionBlurAmount=0.f;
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
    // 目地の下地をタイルの実範囲（西端 -1600 ～ 東端 1000 cm）に合わせる。
    B({WardInterior::FloorCenter, 0, -9.2}, {WardInterior::FloorWidth, 3400, 18}, 0x68756f);
    // Cook the instanced shader variant without modifying the checked-in M_Ward.
    auto InstanceBase=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Real/M_WardInstancedV1.M_WardInstancedV1"));
    auto InstancePaint=[&](UInstancedStaticMeshComponent *Mesh,int Color,float Glow,float Roughness)
    {
        auto Paint=UMaterialInstanceDynamic::Create(InstanceBase?InstanceBase:Base.Get(),Mesh);
        if(!Paint)return;
        Paint->SetVectorParameterValue(TEXT("Paint"),Pig(Color));
        Paint->SetVectorParameterValue(TEXT("Glow"),Pig(Color)*(Glow+.165f));
        Paint->SetScalarParameterValue(TEXT("Steel"),.03f);
        Paint->SetScalarParameterValue(TEXT("Finish"),Roughness);
        Mesh->SetMaterial(0,Paint);
    };
    // Two material batches replace 728 individually registered floor components.
    for (int Checker = 0; Checker < 2; ++Checker)
    {
        auto Tiles = NewObject<UInstancedStaticMeshComponent>(Room);
        Tiles->SetupAttachment(Room->GetRootComponent());
        Tiles->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        InstancePaint(Tiles, Checker ? 0xa4aba0 : 0xabb3a9, 0.f, Checker ? .39f : .43f);
        Tiles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Tiles->SetCastShadow(false);
        Tiles->RegisterComponent();
        for (int X = -16; X < 10; X++)
            for (int Y = -14; Y < 14; Y++)
                if (FMath::Abs(X + Y) % 2 == Checker)
                    Tiles->AddInstance(FTransform(R::ZeroRotator, V(X * 100. + 50, Y * 100. + 50, -3),
                                                   V(.998, .998, .06)));
    }
    // 廊下の案内帯は出入口を避け、単一バッチで床面から少しだけ浮かせる。
    auto LaneTrim = NewObject<UInstancedStaticMeshComponent>(Room);
    LaneTrim->SetupAttachment(Room->GetRootComponent());
    LaneTrim->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    InstancePaint(LaneTrim,0x587970,0.f,.44f);
    LaneTrim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    LaneTrim->SetCastShadow(false);
    LaneTrim->RegisterComponent();
    for (int S : {-1, 1})
        for (const auto &Span : WardInterior::Guides)
            LaneTrim->AddInstance(FTransform(R::ZeroRotator,
                V((Span.Left + Span.Right) * .5, S * WardInterior::GuideY, .05),
                V((Span.Right - Span.Left) * .01, .05, .002)));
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
                    Part(Room, {X + U * 42, W + H * 85, WardInterior::WheelRadius},
                         {19, 19, 11}, Ink, 2, 0, nullptr, R(0, 0, 90));
                    B({X + U * 42, W + H * 85, 32}, {6, 6, 44}, Steel, 2);
                }
            B({X, W, 55}, {113, 220, 15}, Steel);
            // ヘッドボード内側に片側 5 mm の余白を残す。
            B({X, W, 72}, {WardInterior::MattressWidth, WardInterior::MattressLength, 20}, Snow);
            // シーツは BuildBays で6床分をまとめて生成する。
            B({X, W + S * 70, 87}, {89, 54, 22}, Snow, 1);
            for (int U : {-1, 1})
            {
                B({X + U * WardInterior::MattressWidth * .5, W, 76}, {1.4, 203, 1.3}, 0x93aead);
                B({X + U * 55, W, 103}, {5, 204, 5}, Steel);
                B({X, W + U * 107, 82}, {115, 7, 57}, Snow);
            }
            B({X + 85, W, 2.5}, {11, 11, 5}, Steel, 2);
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
    Part(Ceiling, {-250, 0, WardInterior::CeilingFace + 5}, {2740, 2780, 10}, 0xd6d7ce);
    for (int J = -13; J <= 9; J++)
        Part(Ceiling, {J * 108., 0, 361}, {1, 2690, 2}, 0x9c9f99);
    for (int K = -12; K <= 12; K++)
        Part(Ceiling, {-250, K * 108., 361}, {2580, 1, 2}, 0x9c9f99);
    for (int J = -3; J <= 1; J++)
        for (int K = -2; K <= 2; K++)
        {
            V Mid(J * 432. + 54., K * 540. + 54., WardInterior::CeilingFace - 3.);
            Part(Ceiling, Mid, {46, 154, 6}, 0xb6b9bc);
            Part(Ceiling, Mid - V(0, 0, 4), {42, 150, 4}, 0x71828c);
            for (int U : {-1, 1})
                Part(Ceiling, Mid + V(U * 9., 0, -7), {14, 143, 3}, 0xf7faff, 0, 3.8f);
            if (J % 2 == 0)
            {
                Part(Ceiling, Mid + V(108, 0, -.5), {54, 54, 7}, Steel);
                for (int H = -5; H <= 5; H++)
                    Part(Ceiling, Mid + V(108. + H * 4., 0, -4), {2, 45, 2}, Ink);
            }
        }
    // 配管と吊り金具も天井に所属させ、俯瞰時の切り替えに追従させる。
    for (int S : {-1, 1})
    {
        const double PipeY = S * WardInterior::PipeY;
        Part(Ceiling, {0, PipeY, WardInterior::PipeZ}, {9, 9, 1560}, 0x859894, 2, 0, nullptr, R(90, 0, 0));
        for (double Support : {-767., -530., 0., 530., 767.})
            Part(Ceiling, {Support, PipeY, (WardInterior::CeilingFace + WardInterior::PipeZ) * .5},
                 {5, 5, WardInterior::CeilingFace - WardInterior::PipeZ}, Steel);
    }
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
        // 椅子列の端にも肘掛けを付ける。
        B({848, Y - 250, 58}, {56, 4, 6}, Steel);
        B({826, Y - 250, 46}, {4, 4, 24}, Steel);
        B({846, Y - S * 325, 50}, {67, 72, 5}, 0xb79870);
        B({846, Y - S * 325, 25}, {11, 11, 49}, Steel, 2);
        B({846, Y - S * 325, 2.5}, {54, 54, 5}, Steel, 2);
        for (int J = 0; J < 4; J++)
            B({836. + J, Y - S * 331 + J, 53.5 + J * 2}, {31, 22, 2}, J % 2 ? Snow : 0x537486);
        B({864, Y - S * 302, 62.5}, {9, 9, 20}, 0xbcd2ce, 2);
        B({864, Y - S * 302, 74.5}, {6, 6, 4}, 0x286b84, 2);
    }

    // 待合の両端は既存の移動・カメラ範囲外。閲覧棚と停車中の医療ワゴンを配置。
    {
        constexpr double X = WardInterior::FurnitureX, Y = WardInterior::FurnitureY;
        B({X, -Y, 24}, {54, 94, 48}, 0xa78664);
        B({X + 24, -Y, 64}, {6, 94, 32}, 0x826342);
        for (int Side : {-1, 1})
            B({X, -Y + Side * 45, 64}, {54, 4, 32}, 0xa78664);
        B({X, -Y, 82}, {56, 96, 4}, 0xc3a57d);
        for (int Index = 0; Index < 6; ++Index)
            B({X - 4, -Y - 37 + Index * 8, 61}, {31, 7, 26}, Index % 2 ? 0x5f8077 : 0xb9c2bd);
        for (int I : {-1, 1})
            for (int J : {-1, 1})
            {
                const V Axle(X + I * 19, Y + J * 29, 6);
                Part(Room, Axle, {12, 12, 5}, Ink, 2, 0, nullptr, R(90, 0, 0));
                B(Axle + V(0, 0, 42), {3, 3, 84}, Steel, 2);
            }
        for (double Z : {24., 52., 84.})
            B({X, Y, Z}, {44, 64, 4}, 0xb6c5c2);
        B({X, Y + 29, 90}, {41, 3, 3}, Steel);
        B({X, Y - 10, 63}, {36, 33, 18}, 0x608f8e);
        B({X - 6, Y - 9, 95}, {10, 10, 18}, Snow, 2);
        B({X - 6, Y - 9, 106}, {6, 6, 4}, 0x396b74, 2);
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
    // 受付カウンターの腰壁と巾木、記入台、呼び鈴。
    B({900, 0, (WardInterior::CounterTop + WardInterior::CounterBottom) * .5}, {55, 389, 6}, 0xac8359);
    B({901, 0, WardInterior::CounterBottom * .5}, {40, 380, WardInterior::CounterBottom}, 0x79958e);
    B({880, 0, 6}, {3, 380, 12}, 0x485d59);
    B({900, -263, 94}, {52, 105, 6}, 0xac8359);
    B({905, -263, 45.5}, {28, 92, 91}, 0x79958e);
    B({891, -263, 97.5}, {26, 34, 1}, Snow);
    B({891, 62, WardInterior::CounterTop + 1}, {15, 15, 2}, Ink, 2);
    B({891, 62, WardInterior::CounterTop + 2}, {13, 13, 10}, Steel, 1);
    B({891, 62, WardInterior::CounterTop + 8}, {4, 4, 3}, Ink, 2);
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

    for (int X = -1; X <= 1; X++)
        for (int J = -1; J <= 1; J++)
        {
            double U = X * 606., Y = J * 808.;
            B({U, Y, 1069}, {180, 53, 9}, Ink);
            B({U, Y, 1062}, {170, 44, 6}, Snow, 0, 6);
            Light({U, Y, 408}, J < 0 ? 0xffebd7 : J > 0 ? 0xc9eeff : 0xf2faff, 7200, 1040, J == 0 || X == 0);
        }

    DustMesh = NewObject<UInstancedStaticMeshComponent>(Room);
    DustMesh->SetupAttachment(Room->GetRootComponent());
    DustMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    InstancePaint(DustMesh,0xd6d6bc,.025f,.51f);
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
    BuildBays();
    for (int K = 0; K < 3; K++)
        Make(K, K);
    Light({-320, -130, 244}, 0xffdfbb, 5400, 720, false);
    Light({-230, 340, 278}, 0xb5ebff, 2850, 610, false);
    Light({191, 22, 252}, 0xffead3, 3800, 575, false);
    Test =
        FParse::Param(FCommandLine::Get(), TEXT("WardTest")) || FParse::Param(FCommandLine::Get(), TEXT("WardBench")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardVisualQA")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardEnvironmentQA")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardPoseQA")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardFacilityQA")) ||
        FParse::Param(FCommandLine::Get(), TEXT("WardHandQA"));
    // 比較モードで補助光が末尾に追加されても対象を変えない。
    DriftLight=WardLights.Num()-4;
    Preferences(false);
    KeyMap(true);
}
#include "WardSecondary.inl"
void FContender::SelectTorso(int Quality)
{
    const bool Reduced=WardTorsoLOD::UseReduced(Quality,FaceDetailBand,PrepareLowTorso,TorsoPreview);
    if (Reduced==ReducedTorso || TorsoRimMeshes.Num()!=2)return;
    // 両側の準備が整ってからまとめて切り替える。不完全な場合は従来の両面を維持。
    for (auto Panel:TorsoRimMeshes)
        if (!Panel || !Panel->GetProcMeshSection(0) || !Panel->GetProcMeshSection(1))return;
    for (auto Panel:TorsoRimMeshes)
    {
        Panel->SetMeshSectionVisible(0,!Reduced);
        Panel->SetMeshSectionVisible(1,Reduced);
    }
    ReducedTorso=Reduced;
}

void FContender::SkinArms(double Dt, double Speed)
{
    if (Secondary)
    {
        Secondary->Skin(*this,Dt,Speed);
        return;
    }
    auto Skin = [](TArray<FArmSurface> &Surfaces, USceneComponent **Joints)
    {
        for (auto &Arm : Surfaces)
        {
            FQuat Bend = Joints[Arm.Side]->GetRelativeRotation().Quaternion();
            if (Arm.HasBend && Arm.LastBend.Equals(Bend, .0001f))
                continue;
            Arm.LastBend = Bend;
            Arm.HasBend = true;
            for (int i = 0; i < Arm.Rest.Num(); i++)
            {
                float W = Arm.Weights[i];
                if (W <= 0)
                    continue;
                auto Q = W >= 1 ? Bend : FQuat::Slerp(FQuat::Identity, Bend, W);
                Arm.Current[i] = Arm.Pivot + Q.RotateVector(Arm.Rest[i] - Arm.Pivot);
                Arm.Directions[i] = Q.RotateVector(Arm.Normal[i]);
            }
            Arm.Mesh->UpdateMeshSection_LinearColor(0, Arm.Current, Arm.Directions, Arm.UV, {}, {}, false);
        }
    };
    Skin(Sleeves, Elbows);
    Skin(TrouserLegs, Knees);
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
    TMap<int,int> Loop;
    int SlotOf(int Index) const
    {
        const int *Slot=Loop.Find(Index);
        return Slot ? *Slot : -1;
    }
    FHeadSource()
    {
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("WardData/Head.bin"))))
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
            if (File.IsError() || !FMath::IsFinite(X) || !FMath::IsFinite(Y) || !FMath::IsFinite(Z)) return;
            Positions.Add(V(X, Y, Z));
        }
        // Ordered LOD2 bottom edge, 25 segments per half, paired with the torso.
        static const int Rim[] = {2987, 5857, 5858, 5859, 5860, 5845, 5846, 5847, 5848, 5833, 5834, 5728, 5729,
                                  5766, 5908, 5907, 5922, 5921, 5964, 5961, 5974, 5975, 5976, 5960, 5959, 3008,
                                  3009, 3010, 3048, 3047, 3046, 3011, 3014, 2850, 2851, 2836, 2837, 2695, 2658,
                                  2657, 2763, 2762, 2777, 2776, 2775, 2774, 2789, 2788, 2787, 2786};
        static_assert(sizeof(Rim)/sizeof(Rim[0])==WardSeam::Count);
        for (int K=0; K<WardSeam::Count; ++K)
            Loop.Add(Rim[K], (K+12)%WardSeam::Count);
        WardSeam::Boundary Ring;
        TArray<FIntVector> Loaded;
        Loaded.Reserve(Num);
        for (int32 I = 0; I < Num; I++)
        {
            int32 A, B, C;
            File << A << B << C;
            if (File.IsError() || A<0 || B<0 || C<0 || A>=Count || B>=Count || C>=Count) return;
            if (FMath::Min3(Positions[A].Z, Positions[B].Z, Positions[C].Z)<=145.5) continue;
            if (A<5999) Ring.Triangle(SlotOf(A),SlotOf(B),SlotOf(C));
            Loaded.Add(FIntVector(A,B,C));
        }
        // 不完全なメッシュを部分的に表示せず、従来の一体型の人物表示へ戻す。
        if (File.AtEnd() && Ring.Complete()) Faces=MoveTemp(Loaded);
    }
};
} // namespace
#include "MorphBake.inl"
#include "WardHair.inl"
#include "WardFaceDetails.inl"
namespace
{
bool FitFace(FContender &F, double Scale)
{
    static const FHeadSource Source;
    if (!Source.Faces.Num())
        return false;
    int ID = F.Portrait;
    double Width = ID == 3 ? 1.11 : ID == 4 ? 1.02 : (ID == 1 || ID == 5) ? .96 : 1.02;
    double Height = ID == 3 ? .98 : ID == 4 ? 1.065 : 1.;
    const double Loft = ID == 3 ? .2 : ID == 4 ? 1.48 : .84;
    const WardExpression::EyeFrame Eyes{Width,Height,Loft,Scale/.145};
    F.Skin = NewObject<UProceduralMeshComponent>(F.Body);
    F.Skin->SetupAttachment(F.Head);
    F.Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TArray<int32> Indices;
    TMap<int, int> Seen, EyeSeen;
    TArray<int> EyeTris;
    const auto &Loop=Source.Loop;
    auto SlotOf=[&](int Index){return Source.SlotOf(Index);};
    for (auto Triangle : Source.Faces)
    {
        if (Triangle.X >= 8243)
            continue;
        bool Globe = Triangle.X >= 7799;
        bool Back =
            Source.Positions[Triangle.X].Y + Source.Positions[Triangle.Y].Y + Source.Positions[Triangle.Z].Y < 6.;
        if (!Globe)
            Back=WardSeam::BackOfTriangle(SlotOf(Triangle.X),SlotOf(Triangle.Y),SlotOf(Triangle.Z),Back);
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
                double Sign = FMath::Sign(Q.X);
                V Center(Sign * 3.185, 9.555, 160.745);
                V Delta = Q - Center;
                const auto SurfacePoint=Eyes.Position(Q.X,Q.Y,Q.Z);
                const auto SurfaceNormal=Eyes.Normal(Q.X,Q.Y,Q.Z);
                const auto Pivot=Eyes.Center(Sign>0.);
                V Norm = V(SurfaceNormal.X,SurfaceNormal.Y,SurfaceNormal.Z).GetSafeNormal();
                V P(SurfacePoint.X,SurfacePoint.Y,SurfacePoint.Z);
                int Index = F.Neutral.Add(P);
                F.Normal.Add(Norm);
                F.BindPose.Add(Q);
                F.BindIndices.Add(N);
                F.Muscles.Add(FVector4f(0, 0, 0, Q.Z));
                F.FaceUV.Add({0, 0});
                F.CollarUV.Add({0, 0});
                F.Pores.Add({0, 0});
                F.Complexion.Add(FLinearColor::White);
                F.NeckAnchor.Add(0.f);
                F.FaceRimSlots.Add(-1);
                F.FaceRimBack.Add(0);
                int J = F.EyeIndices.Add(Index);
                EyeTris.Add(J);
                EyeSeen.Add(N, J);
                F.EyeNormals.Add(Norm);
                // 各眼で一つの回転中心を使用し、視線移動時に眼球が変形するのを防ぐ。
                F.EyeCenters.Add(V(Pivot.X,Pivot.Y,Pivot.Z));
                double Radius = ID == 3 ? .50 : ID == 1 ? .54 : .525;
                double D = FMath::Sqrt(Delta.X * Delta.X + Delta.Z * Delta.Z);
                F.IrisUV.Add({WardExpression::IrisUV(Delta.X,Radius),WardExpression::IrisUV(Delta.Z,Radius)});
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
            const double Face=FMath::Clamp((Q.Y-5.)*.17,0.,1.);
            // 毛根と同じ頂点変換を使い、首のくびれはその下の範囲だけに適用する。
            V P=WardScalp::Shape(Q,ID);
            const double Neck=FMath::Clamp((149.1-Z)/2.6,0.,1.);
            P.Y*=1.-(.31/.97)*Neck;
            P.X=FMath::Lerp(P.X,(Q.Y-.85)*.66,Neck);
            const double Depth=P.X,Lateral=P.Y;
            double A = FMath::Atan2(Side, Q.Y + .5);
            bool Locked = Loop.Contains(N);
            if (Locked)
            {
                A = PI * (Loop[N] / 25. - .5);
                P = V(30 * FMath::Cos(A) - 6, WardSeam::Width(ID) * FMath::Sin(A), -5) * .145;
            }
            double C = FMath::Cos(A), S = FMath::Sin(A);
            // Keep both sides of each triangle inside the same photograph.
            double Mix = Locked ? 1. : 1. - FMath::SmoothStep(147.7, 151.4, Z);
            Mix *= Locked ? 1. : 1. - FMath::SmoothStep(5.8, 9.8, Q.Y);
            const auto Tex=WardSeam::Sample(F.Job,Back,S);
            F.CollarUV.Add({Tex.U,Tex.V});
            if (!Locked)
            {
                double Taper = (1. - FMath::SmoothStep(147., 151.3, Z)) * (1. - FMath::SmoothStep(5.2, 8., Q.Y));
                // 顎の形を残しつつ、首下端と同じ楕円に近づける。
                P.Y = FMath::Lerp(P.Y, WardSeam::Width(ID)*.145*S, Taper);
                P.X = FMath::Lerp(P.X, (30.*C-6.)*.145, Taper);
                P.X += WardBody::NeckRelief(Z,Q.Y,Side);
            }
            FLinearColor CollarTint = WardCollarTint(ID, 200., S);
            CollarTint.A = Mix;
            F.Complexion.Add(CollarTint);
            // Movement anchoring is anatomical, not dependent on the photo UV blend.
            F.NeckAnchor.Add(Locked ? 1.f : float(1. - FMath::SmoothStep(147.5, 152.4, Z)));
            F.FaceRimSlots.Add(Locked ? Loop[N] : -1);
            F.FaceRimBack.Add(uint8(Back));
            P *= Scale / .145;
            // 毛先の孤立した画素と背面のマゼンタを避け、幅のある最初の列から読む。
            const int FirstRow=(ID==4 || ID==5)?3:0;
            const int *Row = Portraits[ID][FMath::Clamp(FMath::RoundToInt((171.8 - Z) * 5.), FirstRow, 129)];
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
            F.Pores.Add({WardExpression::PoreU(Side,Q.Y,Temple), (Z - 145.) * .043});
            double Arc = FMath::Clamp((Back ? Q.Y + 6.8 : 10.8 - Q.Y) / (Back ? 9. : 8.8), 0., 1.);
            double Profile = Center + (Back ? 1. : -1.) * FMath::Sign(Side) * (Right - Left) * (.30 + .174 * Arc);
            U = FMath::Lerp(U, Profile, Temple);
            F.BindPose.Add(Q);
            F.BindIndices.Add(N);
            F.FaceScale = Scale / .145;
            int Index = F.Neutral.Add(P);
            Seen.Add(Key, Index);
            Indices.Add(Index);
            auto Radial = V(Depth, Lateral * 1.34, (Z - 160) * .72).GetSafeNormal();
            F.Normal.Add(
                FMath::Lerp(Radial, V(C, S * 30 / WardSeam::Width(ID), 0).GetSafeNormal(), Mix).GetSafeNormal());
            F.FaceUV.Add(
                {U / ((ID > 2 || ID == 1) ? 1774. : 1254.), (Row[0] + .5) / ((ID > 2 || ID == 1) ? 887. : 1254.)});
            double Eye = FMath::Exp(-FMath::Square((FMath::Abs(Side) - 3.15) / 1.94)) * Face;
            double Brow = Eye * FMath::Exp(-FMath::Square((Z - 162.6) / 1.16));
            double Lip =
                Face * FMath::Exp(-FMath::Square((Z - 153.5) / 1.15) - FMath::Square((FMath::Abs(Side) - 2.1) / 1.6));
            F.Muscles.Add(FVector4f(Eye, Brow, Lip, Z));
        }
    }
    // 頭部の表裏に分かれた同一頂点では、首の肌だけ両写真の対応する端へ寄せる。
    // 三角形内で表裏をまたぐと原画の背景を拾うので、別々のUV島は維持する。
    for (int K=0; K<F.Neutral.Num(); ++K)
    {
        if (F.FaceRimSlots[K]>=0 || F.BindIndices[K]>=5999 || F.Complexion[K].A<=0.f) continue;
        const bool Back=F.FaceRimBack[K]!=0;
        if (!Seen.Contains(F.BindIndices[K]*2+int(!Back))) continue;
        const auto Tex=WardSeam::Sample(F.Job,Back,F.Neutral[K].Y<0. ? -1. : 1.);
        F.CollarUV[K]=FVector2D(Tex.U,Tex.V);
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
            F.Normal[K] = FMath::Lerp(F.Normal[K], N, .8 * (1. - F.NeckAnchor[K])).GetSafeNormal();
    }
    // The portrait defines the face; the actual job defines the torso scan.
    auto SeamMaterial = LoadObject<UMaterialInterface>(
        nullptr, *FString::Printf(TEXT("/Game/Real/M_WardFaceSeamV1_%d.M_WardFaceSeamV1_%d"), ID, ID));
    const bool SkinPreview=FParse::Param(FCommandLine::Get(),TEXT("WardVisualQA")) &&
                           FParse::Param(FCommandLine::Get(),TEXT("WardSkinSSSPreview"));
    if(SkinPreview)
        SeamMaterial=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(
            TEXT("/Game/Real/M_WardFaceSSSPreviewV1_%d.M_WardFaceSSSPreviewV1_%d"),ID,ID));
    auto CollarScan = LoadObject<UTexture2D>(
        nullptr, *FString::Printf(TEXT("/Game/Real/Scan%d.Scan%d"), F.Job, F.Job));
    // 表情・視線・首の位置とUV1は保持。新素材が揃わない場合は元の写真と毛穴を使う。
    auto Atlas=SkinPreview ? nullptr : WardPortraitTexture(ID);
    auto BackPhoto=Atlas ? WardBackTexture(ID) : nullptr;
    auto ThreeViews=BackPhoto && CollarScan ? LoadObject<UMaterialInterface>(
        nullptr,TEXT("/Game/Real/M_WardWomenFaceV1.M_WardWomenFaceV1")) : nullptr;
    if (ThreeViews)
    {
        SeamMaterial=ThreeViews;
        F.ViewMix.Reserve(F.Neutral.Num());
        for (int K=0;K<F.Neutral.Num();++K)
        {
            const auto &Q=F.BindPose[K];
            const auto Photo=WardPortrait::Rig(ID,Q.X,Q.Y,Q.Z);
            const bool Rear=F.FaceRimBack[K]!=0;
            F.FaceUV[K]=Rear ? WardBackUV(ID,WardPortrait::RearRow(ID,WardPortrait::RigRow(Q.Z)),Q.X/7.6)
                             : FVector2D(Photo.FrontU,Photo.FrontV);
            F.Pores[K]=FVector2D(Photo.SideU,Photo.SideV);
            F.ViewMix.Add({Photo.Side,Rear?1.:0.});
        }
    }
    F.Skin->CreateMeshSection_LinearColor(0, F.Neutral, Indices, F.Normal, F.FaceUV, F.CollarUV, F.Pores, F.ViewMix,
                                          F.Complexion, TArray<FProcMeshTangent>(), false, false);
    if (SeamMaterial && CollarScan)
    {
        auto FaceMaterial = UMaterialInstanceDynamic::Create(SeamMaterial, F.Skin);
        FaceMaterial->SetTextureParameterValue(TEXT("WardCollarTexture"), CollarScan);
        if (ThreeViews)
        {
            FaceMaterial->SetTextureParameterValue(TEXT("WardPortraitAtlas"),Atlas);
            FaceMaterial->SetTextureParameterValue(TEXT("WardBackTexture"),BackPhoto);
        }
        F.Skin->SetMaterial(0, FaceMaterial);
        F.SkinPreviewReady=SkinPreview;
        F.SeamReady=true;
    }
    else
    {
        // Keep compatibility until Build.cmd regenerates the materials.
        F.Skin->SetMaterial(
            0, LoadObject<UMaterialInterface>(
                   nullptr, *(ID == 1 || ID == 5 ? FString::Printf(TEXT("/Game/Real/M_Portrait%d.M_Portrait%d"), ID, ID)
                                                 : FString::Printf(TEXT("/Game/Real/M_Dermis%d.M_Dermis%d"), ID, ID))));
    }
    TArray<V> Globes;
    for (auto N : F.EyeIndices)
        Globes.Add(F.Neutral[N]);
    F.Skin->CreateMeshSection_LinearColor(1, Globes, EyeTris, F.EyeNormals, F.IrisUV, F.WhiteUV, {}, {}, F.EyeTint, {},
                                          false,false);
    F.Skin->SetMaterial(1, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real/M_Cornea.M_Cornea")));
    F.Skin->RegisterComponent();
    FWardFaceDetails::Attach(F,Indices);
    if (!FParse::Param(FCommandLine::Get(), TEXT("WardNoHair")))
    {
        const bool Variant = ID==0 && FParse::Param(FCommandLine::Get(),TEXT("WardVisualQA")) &&
                             FParse::Param(FCommandLine::Get(),TEXT("WardSidePart"));
        const int GroomID=Variant?6:ID;
        auto Asset=LoadObject<UGroomAsset>(nullptr,*FString::Printf(
            TEXT("/Game/Real/WardGroomV2_%d.WardGroomV2_%d"),GroomID,GroomID),nullptr,LOAD_NoWarn);
        F.FittedGroom=Asset!=nullptr;
        if(!Asset && !Variant)
            Asset=LoadObject<UGroomAsset>(nullptr,ID==5?TEXT("/Game/Real/MisakiBob.MisakiBob"):
                                          *FString::Printf(TEXT("/Game/Real/Hair%d.Hair%d"),ID,ID));
        if (Asset)
        {
            auto Hair = NewObject<UGroomComponent>(F.Body);
            Hair->SetupAttachment(F.Head);
            Hair->SetRelativeScale3D(V(Scale / .145));
            Hair->SetGroomAsset(Asset);
            Hair->RegisterComponent();
            if (F.Secondary && !Variant) F.Secondary->BuildHair(F,Source);
        }
    }
    return true;
}
void ApplyMotion(FContender &F, int I, double Speed, float Dt, V Aim)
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
        FQuat Upper = R(Channel(J + 2), 0, K ? -7 : 7).Quaternion();
        FQuat Lower = R(9 * (1 - F.Blend) + Channel(J + 3), 0, 0).Quaternion();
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
            // 投球時の基準方向にも、制服・体型に合わせた関節位置を用いる。
            const auto &JointRows=WardApparel::Limb[F.Job][K];
            const double Breadth=WardBody::Select(WardBody::Breadths,F.Portrait);
            const V Forearm(0,(JointRows.Wrist-JointRows.Elbow)*Breadth,-186);
            FQuat ThrowUpper = FQuat::FindBetweenNormals(F.Elbows[K]->GetRelativeLocation().GetSafeNormal(),
                                                        V(Get(0), Get(1), Get(2)).GetSafeNormal());
            FQuat ThrowLower = FQuat::FindBetweenNormals(Forearm.GetSafeNormal(),
                                                        V(Get(3), Get(4), Get(5)).GetSafeNormal());
            Upper = FQuat::Slerp(Upper, ThrowUpper, Mix);
            Lower = FQuat::Slerp(Lower, ThrowUpper.Inverse() * ThrowLower, Mix);
        }
        F.Arms[K]->SetRelativeRotation(Upper);
        F.Elbows[K]->SetRelativeRotation(Lower);
    }
    F.SkinArms(Dt,Speed);
    double Z = FMath::Max(-9. * F.BodyScale / .145, Drop - 571. * F.BodyScale) + Channel(8) * .31;
    const bool Aiming=F.Charging || F.Fire>0 || F.Windup>0 || F.Dash>0 || F.Impact>0;
    const double PreviousYaw=F.Body->GetActorRotation().Yaw;
    const double TargetYaw=Aim.IsNearlyZero()?PreviousYaw:Aim.Rotation().Yaw+Channel(10)*.6;
    const R Facing(0,WardCamera::Facing(PreviousYaw,TargetYaw,Dt,Aiming),Channel(9)*.16);
    // 踵とつま先の最低点を膝屈曲・脚の開き・胴の傾きを含めて求める。
    // 空中のフレームは元の高さを保つ。衝突判定用の F.P には触れない。
    // 走行時の上下動と台車の追従を評価するまでは比較用の撮影時のみ適用。
    static const bool GroundPreview=FParse::Param(FCommandLine::Get(),TEXT("WardVisualQA")) &&
                                    FParse::Param(FCommandLine::Get(),TEXT("WardGroundPreview"));
    if(GroundPreview)
    {
        const V Up=Facing.Quaternion().UnrotateVector(V::UpVector);
        for(const auto &Leg:F.TrouserLegs)
        {
            const auto Transform=F.Legs[Leg.Side]->GetRelativeTransform();
            const V LocalUp=Transform.InverseTransformVectorNoScale(Up);
            const double Origin=V::DotProduct(Transform.GetLocation(),Up);
            const int First=FMath::Max(0,Leg.Current.Num()-2-WardApparel::SoleVertices);
            double Low=1.e9;
            for(int Index=First;Index<Leg.Current.Num()-2;++Index)
                Low=FMath::Min(Low,V::DotProduct(LocalUp,Leg.Current[Index]));
            Z=WardApparel::FloorLimit(Z,Origin+Low);
        }
    }
    F.Body->SetActorLocationAndRotation(F.P + V(0, 0, Z),Facing);
}
} // namespace
void AWardHUD::AnimateFace(int I)
{
    auto &F = People[I];
    if (!F.Skin || F.Wait > 0 || Mode == 3)
        return;
    // Menu, player and QA remain full-rate. Only distant NPC upload cadence changes.
    // Head rotation and neck compensation are updated together below, even on low quality.
    const bool UseDistanceLOD=!Test || FParse::Param(FCommandLine::Get(),TEXT("WardBench"));
    F.FaceDetailBand=(UseDistanceLOD && Mode && I!=0 && Cam) ?
        WardFaceLOD::Band(V::Dist(Cam->GetActorLocation(),F.Body->GetActorLocation()),F.FaceDetailBand,Options[15]):0;
    F.SelectTorso(Options[15]);
    float FacePeriod=WardFaceLOD::Period(F.FaceDetailBand);
    if ((Time>=F.LastFace && Time-F.LastFace+1.e-5f < FacePeriod) || (!Test && F.Body->IsHidden()))
        return;
    F.LastFace = Time;
    double Phase = Time + I * .827 + F.Portrait * .217;
    double Blink = WardExpression::Blink(Phase,I,FacePeriod);
    double Hurt = WardExpression::Impact(F.Impact);
    double BrowLift = .26 * FMath::Sin(Phase * 1.9) - .60 * Hurt;
    double Exhale = WardExpression::Breath(Phase,Mode==1);
    double Exert = WardExpression::ThrowTension(F.Fire,I!=0);
    double Fatigue = Mode == 1 ? FMath::Clamp((100. - F.HP) / 100. + (90. - Left) / 180., 0., 1.) : 0.;
    BrowLift -= .10 * Fatigue;
    double Squint = FMath::Max(FMath::Max(Blink, Hurt), .09 * Fatigue);
    double Jaw = .08 + Exhale * (.14 + .12 * Fatigue) + Exert * .42 + Hurt * .72;
    double Smile = Mode == 2 ? (Points[F.Side] > Points[1 - F.Side] ? 1. : -.6) : .32 * FMath::Sin(Phase * 1.7) - Hurt;
    const double BreathPitch=(Exhale-.5)*.28*(1.-Hurt);
    F.Head->SetRelativeRotation(R(1.1 * FMath::Sin(Phase * 2) + Hurt * 9 + BreathPitch, 4 * FMath::Sin(Phase * 1.05),
                                  1.4 * FMath::Cos(Phase * 1.26) + Hurt * 5));
    TArray<V> Pose = F.Neutral;
    TArray<FVector2D> UV = F.FaceUV;
    auto &Rig = Rigs[F.Portrait];
    if (!Rig)
        Rig = MakeShared<FWardRig>(F.Portrait);
    if (!F.Fitted)
    {
        for (auto &Ref : F.BindPose)
            Ref = Rig->FitRest(Ref);
        F.Fitted = true;
    }
    bool Solved =
        Rig->Solve(F, Pose, Squint, BrowLift - .54 * Exert, Smile * .59, Jaw * .47, Hurt, I == 0 && !CaptureOff);
    if (!Solved)
    {
        // リグがない場合も、写真ごとの行と頭部の高さに合わせて上下のまぶたを閉じる。
        const double Height=F.Portrait==3?.98:F.Portrait==4?1.065:1.;
        const double Loft=F.Portrait==3?.2:F.Portrait==4?1.48:.84;
        const WardExpression::EyeFrame Lids{1.,Height,Loft,F.FaceScale};
        const double LidZ=Lids.Position(0.,0.,160.45).Z;
        const double Pixels=(F.Portrait>2 || F.Portrait==1)?887.:1254.;
        for (int N = 0; N < Pose.Num(); N++)
        {
            const auto &W = F.Muscles[N];
            double Z = W.W, EyeZ = Z - 160.45;
            double Weight = FMath::Clamp((153.65 - Z) * 2., 0., 1.) * FMath::Clamp((Z - 146.) / 3., 0., 1.) *
                            FMath::Clamp((Pose[N].X - 1.) / 6., 0., 1.);
            Pose[N].Z += W.Y * (BrowLift - .54 * Exert) + W.Z * Smile * .49 - Jaw * Weight;
            Pose[N].X -= .24 * Jaw * Weight;
            Pose[N].Y += FMath::Sign(Pose[N].Y) * (.12 * Smile * W.Z - .11 * W.Y * Hurt);
            if (FMath::Abs(EyeZ) < 1.5 && W.X > .02)
            {
                const double Fold=WardExpression::LidFold(EyeZ,W.X,Squint);
                Pose[N].Z=FMath::Lerp(Pose[N].Z,LidZ,Fold);
                const int Row=WardExpression::LidSkinRow(EyeZ);
                const double SkinV=F.ViewMix.Num() ?
                    WardPortrait::Rig(F.Portrait,0.,9.,171.8-Row*.2).FrontV :
                    (Portraits[F.Portrait][Row][0]+.5)/Pixels;
                if ((EyeZ>=0. && SkinV<UV[N].Y) || (EyeZ<0. && SkinV>UV[N].Y))
                    UV[N].Y=FMath::Lerp(UV[N].Y,SkinV,Fold);
            }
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
    F.Skin->UpdateMeshSection_LinearColor(0, Pose, Normals, UV, F.CollarUV, F.Pores, F.ViewMix, F.Complexion, {}, false);
    TArray<V> Globes, Glints;
    double GazeYaw = 2.1 * FMath::Sin(Phase * 1.26) - 1.8 * FMath::Sin(Phase * 1.05);
    double GazePitch = .85 * FMath::Sin(Phase * 1.6);
    if (Mode == 1 && F.Target >= 0 && F.Target < 6 && F.Target!=I &&
        People[F.Target].Body && People[F.Target].Wait<=0 && !Private(F.Target))
    {
        V Direction = F.Head->GetComponentTransform().InverseTransformVectorNoScale(People[F.Target].P - F.P);
        if (!Direction.IsNearlyZero())
            GazeYaw += WardExpression::GazeOffset(Direction.Rotation().Yaw);
    }
    auto Look = R(GazePitch, GazeYaw, 0).Quaternion();
    for (int K = 0; K < F.EyeIndices.Num(); K++)
    {
        int N = F.EyeIndices[K];
        Globes.Add(F.EyeCenters[K] + Look.RotateVector(Pose[N] - F.EyeCenters[K]));
        Glints.Add(Look.RotateVector(F.EyeNormals[K]));
    }
    F.Skin->UpdateMeshSection_LinearColor(1, Globes, Glints, F.IrisUV, F.WhiteUV, {}, {}, F.EyeTint, {}, false);
    if (F.FaceDetails) F.FaceDetails->Update(F,Pose);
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
        for (int S : {-1, 1})
        {
            Part(A, {62, S * 31., 58}, {52, 3, 89}, Steel, 0, 0, F.Cart);
            for (int T : {-1, 1})
            {
                Part(A, {62 + T * 21., S * 28., 11}, {16, 7, 16}, Ink, 1, 0, F.Cart);
                Part(A, {62 + T * 21., S * 28., 11}, {9, 9, 9}, Steel, 1, 0, F.Cart);
            }
            Part(A, {62, S * 27., 104}, {52, 3, 6}, Steel, 0, 0, F.Cart);
        }
        for (int N = 0; N < 4; N++)
        {
            Part(A, {62, 0, 29. + N * 19}, {48, 59, 18}, N == 0 ? 0x407882 : 0xd5ddd9, 0, 0, F.Cart);
            Part(A, {37, 0, 29. + N * 19}, {3, 24, 3}, Steel, 0, 0, F.Cart);
        }
        Part(A, {62, 0, 99}, {55, 67, 5}, Steel, 0, 0, F.Cart);
        Part(A, {35, 0, 107}, {5, 67, 5}, Ink, 0, 0, F.Cart);
        for (int K = 0; K < 3; K++)
            Part(A, {69, K * 14. - 15, 110}, {9, 9, 17}, Snow, 2, 0, F.Cart);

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
    const double Scale = WardSeam::Scale(Job,F.Portrait);
    F.BodyScale = Scale;
    F.Walk = FMath::Fmod(I * .137f, 1.f);
    F.Head = Joint(A, BodyRoot, V(0, 0, 1036 * Scale));
    if (FParse::Param(FCommandLine::Get(),TEXT("WardVisualQA")) &&
        FParse::Param(FCommandLine::Get(),TEXT("WardSecondaryMotion")))
        F.Secondary=MakeShared<FWardSecondary>();
    bool Ready = FitFace(F, Scale);
    // 試合開始時にNPCだけを対象とする。中・高画質や選択画面のメモリは増やさない。
    F.TorsoPreview=FParse::Param(FCommandLine::Get(),TEXT("WardVisualQA")) &&
                   FParse::Param(FCommandLine::Get(),TEXT("WardTorsoPreview"));
    F.PrepareLowTorso=Ready && (F.TorsoPreview ||
        (I!=0 && Mode==1 && Options[15]==0 && (!Test || FParse::Param(FCommandLine::Get(),TEXT("WardBench"))) &&
         !FParse::Param(FCommandLine::Get(),TEXT("WardFullTorso"))));
    AnatomySection(A, BodyRoot, Job, F.Portrait, 0, Ready ? 200 : 0, 800, V::ZeroVector, Scale, &F);
    if (F.TorsoPreview)F.SelectTorso(Options[15]);
    if (Job)
    {
        const double BadgeScale = Scale / .145;
        const auto Mount=WardBadge::Fit(Job,F.Portrait);
        const R BadgeRot(0.,Mount.Yaw,0.);
        const V Contact=V(Mount.X,Mount.Y,905)*Scale;
        const V Out=BadgeRot.RotateVector(V(1,0,0))*BadgeScale;
        // 名札の裏面は留め具の位置で布にわずかに接し、帯は表面に載せる。
        Part(A,Contact+Out*WardBadge::Lift,V(WardBadge::Thickness,6.2,3.4)*BadgeScale,
             0xe8ece8,0,0.f,nullptr,BadgeRot);
        Part(A,Contact+Out*WardBadge::StripeLift+V(0,0,6)*Scale,V(WardBadge::StripeThickness,4.8,.6)*BadgeScale,
             0x446d73,0,0.f,nullptr,BadgeRot);
    }
    double Breadth=WardBody::Select(WardBody::Breadths,F.Portrait);
    for (int K = 0; K < 2; K++)
    {
        const auto &Anchor=WardApparel::Limb[Job][K];
        V Shoulder = V(0, Anchor.Shoulder * Breadth, 1231 - 276) * Scale;
        V Elbow = V(0, Anchor.Elbow * Breadth, 1231 - 443) * Scale;
        V Hip = V(0, Anchor.Hip * Breadth, 1231 - 654) * Scale;
        V Knee = V(0, Anchor.Knee * Breadth, 1231 - 905) * Scale;
        F.Arms[K] = Joint(A, BodyRoot, Shoulder);
        F.Elbows[K] = Joint(A, F.Arms[K], Elbow - Shoulder);
        F.Legs[K] = Joint(A, BodyRoot, Hip);
        F.Knees[K] = Joint(A, F.Legs[K], Knee - Hip);
        AnatomySection(A, F.Arms[K], Job, F.Portrait, 1 + K, 230, 750, Shoulder, Scale, &F, Elbow);
        // Continuous skinned trousers avoid two overlapping rigid knee caps.
        AnatomySection(A, F.Legs[K], Job, F.Portrait, 3 + K, 570, 1240, Hip, Scale, &F, Knee);
    }
}

#include "Bays.inl"
void AWardHUD::Award(int Side)
{
    if (Mode != 1)
        return;
    if (FirstSide == -1)
        FirstSide = Side;
    Streak[1 - Side] = 0;
    BestRun[Side] = FMath::Max(BestRun[Side], ++Streak[Side]);
    if (++Points[Side] >= 7 && !Practice)
        Mode = 2;
}
void AWardHUD::BeginRound(int K)
{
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
    NextCall = (Test && !Series) ? 89.f : MatchRandom.FRandRange(83.f, 87.f);
    NoticeTime = 0;
    Choice = K;
    LookYaw = K ? -90 : 90;
    ArmLength = 1;
    ShoulderView = Options[12] != 0;
    CamPitch = ManualHold = 0;
    HitClock = 0;
    Flash = 0;
    Mode = 1;
    Left = 90;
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
    if (Private(J) || F.Safe > 0 || F.Wait > 0 || F.Dash > 0 || Mode != 1)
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
void AWardHUD::Play(float Dt)
{
    if (Mode != 1)
        return;
    HitClock -= Dt;
    Flash -= Dt;
    UpdateCall(Dt);
    if (Mode != 1)
        return;
    if (!Practice)
        Left = FMath::Max(0.f, Left - Dt);
    if (Left <= 0)
    {
        Mode = 2;
        return;
    }
    for (int I = 0; I < 6; I++)
    {
        auto &F = People[I];
        if (F.Wait > 0)
        {
            F.Wait -= Dt;

            F.P = Constrain(F.P, F.P + F.V * Dt);
            F.V *= FMath::Exp(-Dt * 6);
            F.Body->SetActorLocation(F.P + V(0, 0, 78 + FMath::Min(120.f, (2.5f - F.Wait) * 250)));
            F.Body->SetActorScale3D(V(FMath::Clamp((F.Wait - 1.76f) * 1.35f, .001f, .7f)));
            F.Body->AddActorLocalRotation(R(560 * Dt, 0, 260 * Dt));
            if (F.Wait <= 0)
            {
                F.P = SpawnLane(I, F.Side != 0);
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
                double Score =
                    Dist + (!Sight(F.P, Q.P) ? 5000. : 0.) + (Q.Safe > 0 ? 2100. : 0.) - (F.Target == K ? 45. : 0.);
                if (Score < Best)
                {
                    Best = Score;
                    J = K;
                    D = Dist;
                }
            }
            if (K != I && Dist < 103 && Q.Wait <= 0)
                F.P += (F.P - Q.P).GetSafeNormal() * (103 - Dist) * .38f;
        }
        F.Target = J;
        bool Clear = J >= 0 && Sight(F.P, People[J].P);
        V Aim = J < 0 ? V(1, 0, 0) : (People[J].P - F.P).GetSafeNormal();
        V Move = Aim * (D > 420 ? 1. : D < 227 ? -.7f : 0.) + V(-Aim.Y, Aim.X, 0) * FMath::Sin(Time * 2 + I) * .71f;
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
        if (Auto && (I || !IdleTrial) && !Escort && !Attend)
        {
            for (const auto &Danger : Shots)
                if (Danger.Owner == -2 && !Danger.Landed && People[Danger.Caster].Side != F.Side &&
                    V::Dist2D(F.P, Danger.P) < 210)
                    Move = (F.P - Danger.P + V(2, 1, 0)).GetSafeNormal();
            for (const auto &Other : People)
                if (Other.Side != F.Side && Other.Windup > 0 && V::Dist2D(F.P, Other.P) < 520 &&
                    FVector::DotProduct(Other.Drive, F.P - Other.P) > 0)
                    Move = V(-Other.Drive.Y, Other.Drive.X, 0);
        }
        if (Auto && J >= 0 && Bay(F.P) != Bay(People[J].P))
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
        if (Auto && !Escort && !Attend)
            Move = RightLane(F.P, Move);
        if ((I || !IdleTrial) && !Escort && !Attend && Clear && F.Fire <= 0 &&
            (I ? D < 1200 : Test || AutoFire || Down(EKeys::Gamepad_RightTrigger) || Down(Bound[5]) || Down(Bound[4])))
        {
            F.Fire = I ? .93f : .68f;
            F.Charging = true;
        }
        if (!Clear)
            F.Charging = false;
        if (F.Charging && F.Fire <= (I ? .62f : .44f))
        {
            F.Charging = false;
            ShotCount++;
            auto A = Root();
            if (!F.Job)
            {
                Part(A, {0, 0, 0}, {42, 61, 21}, 0xf5eee3, 1);
                Part(A, {0, 0, 0}, {33, 49, 10}, 0xe1e1dc);
                for (int U : {-1, 1})
                    for (int H : {-1, 1})
                        Part(A, {15. * U, 23. * H, 0}, {9, 11, 7}, 0xf4f1e7, 1);
            }
            else if (F.Job == 1)
            {
                Part(A, {0, 0, 0}, {18, 18, 28}, Snow, 2);
                Part(A, {0, 0, 0}, {18.4, 18.4, 13}, 0x22778c, 2);
                Part(A, {0, 0, 16}, {12, 12, 5}, 0x214c66, 2);
            }
            else
            {
                Part(A, {0, 0, -7}, {31, 31, 9}, 0x753826, 2);
                Part(A, {0, 0, -12}, {29, 29, 3}, 0x402426, 2);
                Part(A, {0, 0, 6}, {10, 10, 22}, 0x923d24, 2);
                Part(A, {0, 0, 16}, {19, 19, 14}, 0xa34d2d, 1);
            }
            A->SetActorLocation(F.P + Aim * 47 + V(0, 0, 114));
            Shots.Add({A, F.P + Aim * 47 + V(0, 0, 114), Aim * 1280, I, 0});
            if (!I)
                PopSound(this, 330, 620, .075f);
        }
        if ((I || !IdleTrial) && !Escort && !Attend && Clear && F.Power <= 0 &&
            (I || Test ? D < (F.Job == 0   ? 286
                              : F.Job == 1 ? 490
                                           : 750)
                       : Down(EKeys::Gamepad_FaceButton_Bottom) || Down(Bound[6]) || Down(Bound[7])))
        {
            if (!I)
                PopSound(this, 119, 920, .36f);
            Casts[F.Job]++;
            F.SpecialHit = false;
            F.Power = I ? 8 : 6;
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
                if (F.Job == 2)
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
                    Damage(I, K, 31, F.Drive);
                    People[K].Safe = .38f;
                }
        double Speed = (Escort || Attend) ? 485. : (I ? 308. : 435.);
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
            if (F.Cart)
                F.Cart->SetVisibility(false, true);
            PopSound(this, 320, 55, .13f);
        }
        if (!Series)
            ApplyMotion(F, I, FMath::Min(Speed, V::Dist2D(Previous, F.P) / FMath::Max(.0001f, Dt)), Dt, Aim);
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
            if (!Sight(S.P - S.V * Dt, S.P) || (S.Age <= Dt && !Sight(People[S.Owner].P, S.P)))
            {
                S.Body->Destroy();
                Shots.RemoveAtSwap(N);
                continue;
            }
            S.Body->SetActorLocationAndRotation(S.P, R(520 * S.Age, 350 * S.Age, 0));
            for (int K = 0; K < 6; K++)
                if (!Private(K) && People[K].Side != People[S.Owner].Side && People[K].Wait <= 0 &&
                    Sight(S.P, People[K].P) &&
                    FMath::PointDistToSegment(People[K].P + V(0, 0, 114), S.P - S.V * Dt, S.P) <
                        (People[S.Owner].Job ? 51. : 68.))
                {
                    Damage(S.Owner, K, People[S.Owner].Job ? 11 : 14, S.V.GetSafeNormal());
                    Gone = true;
                    break;
                }
        }
        if (Gone)
        {
            S.Body->Destroy();
            Shots.RemoveAtSwap(N);
        }
    }
}
void AWardHUD::Show()
{
    float W = Canvas->SizeX, H = Canvas->SizeY, U = FMath::Min(W / 1280, H / 720);
    int PatientColor = HighContrast ? 0xffcc33 : Coral, StaffColor = HighContrast ? 0x69bfff : Mint;
    auto Bar = [&](float X, float Y, float Width, float Height, FLinearColor C) {
        DrawRect(C, X * W, Y * H, Width * W, Height * H);
    };
    auto Label = [&](const FString &Text, float X, float Y, float Scale, int C = Snow) {
        Scale *= 1.43f * TextSize;
        float TW, TH;
        UFont *Font = GEngine->GetLargeFont();
        GetTextSize(Text, TW, TH, Font, U * Scale);
        DrawText(Text, FLinearColor(0, 0, 0, .82), X * W - TW * .5f + U, Y * H + U, Font, U * Scale);
        DrawText(Text, Pig(C), X * W - TW * .5f, Y * H, Font, U * Scale);
    };
    FLinearColor BG(.006f, .013f, .028f, .89f);
    if (!Mode)
    {
        Bar(0, 0, 1, .157f, BG);
        Label(TEXT("WARD   /   03     +     NIGHT SHIFT"), .5f, .011f, 1.91f);
        Label(TEXT("精神病棟大乱闘    /    3 対 3     ・     7点先取    90秒"), .5f, .092f, 1.12f, Amber);
        Bar(0, .784f, 1, .216f, BG);
        float CX = Lineup ? .165f + Cursor * .223f : .271f + Cursor * .229f;
        Bar(CX - .071, .79, .142, .006, Pig(Amber));
        if (Lineup)
        {
            const TCHAR *Names[] = {TEXT("[1] 悠  ゆう"), TEXT("[2] 誠  まこと"), TEXT("[3] 蓮  れん"),
                                    TEXT("[4] 美咲  みさき")};
            for (int n = 0; n < 4; n++)
                Label(Names[n], .165 + n * .223, .813, 1.32, n == Cursor ? Amber : Snow);
        }
        else
        {
            Label(Lineup ? TEXT("[ 1 ]    悠") : TEXT("[ 1 ]    患者"), .271f, .808f, 1.42f, Coral);
            Label(Lineup ? TEXT("[ 2 ]    誠") : TEXT("[ 2 ]    看護師"), .5f, .808f, 1.42f, Mint);
            Label(Lineup ? TEXT("[ 3 ]    蓮") : TEXT("[ 3 ]    医師"), .729f, .808f, 1.42f, Mint);
        }
        if (!Lineup)
        {
            Label(TEXT("回転まくら"), .271, .873, .83, Amber);
            Label(TEXT("カート突進"), .5, .873, .83, Amber);
            Label(TEXT("巨大ハンコ"), .729, .873, .83, Amber);
        }
        const TCHAR *Partners[] = {TEXT("美咲・誠"), TEXT("美咲・蓮"), TEXT("美咲・悠"), TEXT("悠・蓮")};
        Label(Lineup ? FString::Printf(TEXT("仲間   %s"), Partners[Cursor]) : FString(TEXT("")), .5, .873, .83, Amber);
        Label(Pad ? TEXT("十字キー  選択     A  決定     Y  患者一覧 / 戻る     RT  連射     X  ノック")
                  : TEXT("TAB  患者4人 / 戻る     ← →  選択     ENTER  決定     攻撃キー長押し  連射     P  設定"),
              .5, .935, .82);
        return;
    }
    for (int I = 0; I < 6; I++)
    {
        auto &F = People[I];
        if (Private(I) || F.Wait > 0)
            continue;
        auto P = Project(F.P + V(0, 0, 203));
        if ((ShoulderView && !I) || P.Z <= 0 || P.X < 0 || P.X > W)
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
    if ((Points[0] == 6 || Points[1] == 6) && Mode == 1 && !Practice)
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
                    Label(Effect.Connected ? TEXT("承認済") : TEXT("要再提出"), P.X / W, P.Y / H - .02, 1.03, 0xff6650);
                }
            }
        }
        if (CallState == 2 && Responder == 0)
            Circle(Door(CallBay), 102, ReadyToKnock() ? Mint : Amber);
    }
    Bar(.02f, .896f, .37f, .077f, BG);
    Label(FString::Printf(TEXT("%s    HP %d    %s  %s"), WardNames[User.Portrait], int(User.HP),
                          Pad ? TEXT("A") : *KeyName(6),
                          User.Power > 0 ? *FString::Printf(TEXT("%.1f"), User.Power) : TEXT("READY")),
          .205f, .91f, 1.08f, Amber);
    if (!CaptureOff && FParse::Param(FCommandLine::Get(), TEXT("WardCaptureActive")))
        Label(TEXT("顔入力   F8 停止"), .88, .032, .8, Amber);
    if (HitClock > 0 && Mode == 1 && !Options[16])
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
    if (CallState && Mode == 1)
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
    if (Mode == 1 && Flash > 0 && !CallState && !Options[16])
        Label(Callout, .5, .22, 1.12, Amber);
    if (Mode == 1)
    {
        int Here = Bay(User.P);
        Label(Here < 0 ? FString(TEXT("中央ホール")) : FString::Printf(TEXT("%d号室"), 301 + Here), .87, .92, .9,
              Amber);
    }
    if (User.Wait > 0)
        Label(FString::Printf(TEXT("復帰まで %.1f秒"), User.Wait), .5f, .43f, 1.5f);
    else if (User.Safe > 0 && Mode == 1)
        Label(FString::Printf(TEXT("無敵 %.1f秒"), User.Safe), .5, .82, .96, Amber);
    if (Mode == 3 && EditKeys)
    {
        Bar(.23, .07, .54, .86, BG);
        Label(TEXT("操作設定   /   キー割り当て"), .5, .105, 1.2, Amber);
        for (int i = 0; i < 10; i++)
        {
            float Y = .202f + i * .052f;
            if (ActionIndex == i)
                Bar(.29, Y - .005, .42, .048, Pig(0x215863));
            Label(Actions[i], .4, Y, .93);
            Label(KeyName(i), .612, Y, .92, i == ActionIndex ? Amber : Snow);
        }
        Label(KeyMessage, .5, .744, .85, Amber);
        Label(TEXT("↑ ↓  選択    ENTER  変更    DELETE  初期化"), .5, .812, .82);
        Label(TEXT("TAB   設定に戻る"), .5, .864, .79);
    }
    else if (Mode == 3)
    {
        Bar(.22, .018, .56, .963, BG);
        Label(TEXT("一時停止    /    設定"), .5, .045, 1.26, Amber);
        const int First = FMath::Clamp(MenuIndex - 7, 0, FMath::Max(0, NumOptions - 15));
        for (int i = First; i < FMath::Min(NumOptions, First + 15); i++)
        {
            float Y = .115f + (i - First) * .045f;
            if (MenuIndex == i)
                Bar(.27, Y - .005, .46, .037, Pig(0x215863));
            Label(OptionNames[i], .408, Y, .82);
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
                Value = Options[i] == 0 ? TEXT("低") : Options[i] == 1 ? TEXT("中") : TEXT("高");
                break;
            case 16:
                Value = Options[i] ? TEXT("軽減") : TEXT("標準");
                break;
            case 17:
                Value = Options[i] == 0 ? TEXT("夜間") : Options[i] == 1 ? TEXT("明るい") : Options[i] == 2 ? TEXT("非常灯") : TEXT("消灯風");
                break;
            }
            Label(Value, .637, Y, .82, MenuIndex == i ? Amber : Snow);
        }
        if (MenuIndex==15 && Options[15]==0 && !People[1].PrepareLowTorso)
            Label(TEXT("遠くの人物の軽量表示は次の試合から適用"),.5,.792,.69,Amber);
        Label(Pad ? TEXT("十字キー  設定    START  再開    B  役変更")
                  : TEXT("↑ ↓  項目     ← →  変更     P  再開     B  役変更     ESC  終了"),
              .5, .844, .8, Amber);
        Label(Pad ? TEXT("左  移動    RT  攻撃    A  必殺技    X  ノック    Y  視点")
                  : FString::Printf(TEXT("%s  攻撃   %s  必殺技   %s  ノック   %s  視点   TAB  キー変更"), *KeyName(4),
                                    *KeyName(6), *KeyName(8), *KeyName(9)),
              .5, .909, .76);
    }
    else if (Mode == 2)
    {
        Bar(.22, .213, .56, .563, BG);
        Label(FString::Printf(TEXT("対戦コード %04d     最長連続得点   患者 %d   医療 %d"), MatchCode, BestRun[0],
                              BestRun[1]),
              .5, .233, .73);
        Label(Points[User.Side] < Points[1 - User.Side] ? TEXT("ヒント  壁の角を使い、突進を横へ避けよう")
              : User.Knocks                             ? TEXT("今夜の名場面  ノックで一件落着！")
              : User.HP == 100 && !User.Wait            ? TEXT("余裕のフィニッシュ！")
                                                        : TEXT("消灯時間、延長決定！"),
              .5, .707, .81, Amber);
        Label(Points[0] == Points[1]                      ? TEXT("引き分け")
              : Points[User.Side] > Points[1 - User.Side] ? TEXT("勝利！")
                                                          : TEXT("敗北"),
              .5, .282, 1.75, Amber);
        Label(FString::Printf(TEXT("自分の記録     KO  %d     ノック成功  %d"), User.KOs, User.Knocks), .5, .385, 1.01);
        for (int i = 0; i < 6; i++)
            Label(FString::Printf(TEXT("%s  %d KO"), WardNames[People[i].Portrait], People[i].KOs), i < 3 ? .38 : .62,
                  .459 + .045 * (i % 3), .8, People[i].Side ? StaffColor : PatientColor);
        Label(Pad ? TEXT("A  再戦      B  役を変更") : TEXT("ENTER 再戦    R 同じ乱数    B 役変更    ESC 終了"), .5,
              .647, .97, Amber);
    }
}
#include "QA.inl"
#include "Series.inl"
#include "WardPoseData.h"
#include "VisualQA.inl"
#include "DoorQA.inl"
#include "FacilityQA.inl"
#include "HandQA.inl"
void AWardHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Room)
        Build();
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
    if (FParse::Param(FCommandLine::Get(), TEXT("WardPoseQA")))
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("WardDoorShots")))DrawDoorQA();
        else DrawPoseQA();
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
    float Dt = FMath::Min(.05f, GetWorld()->GetDeltaSeconds()), Old = Time;
    if (FParse::Param(FCommandLine::Get(), TEXT("WardSeries")))
    {
        SeriesStep();
        return;
    }
    const bool Benchmark = FParse::Param(FCommandLine::Get(), TEXT("WardBench"));
    if (Benchmark)
    {
        static int Step = 0;
        static FString Metrics = TEXT("Frame,FrameMs,GpuMs,Width,Height,ReducedTorsos\n");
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
        {
            int ReducedTorsos=0;
            for (int Index=1;Index<6;++Index)
            {
                const auto &NPC=People[Index];
                if(NPC.ReducedTorso && NPC.Body && !NPC.Body->IsHidden())++ReducedTorsos;
            }
            Metrics +=
                FString::Printf(TEXT("%d,%.5f,%.5f,%d,%d,%d\n"), Step, (Now - Tick) * 1000.,
                                FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), Canvas->SizeX, Canvas->SizeY, ReducedTorsos);
        }
        Tick = Now;
        Dt = 1.f / 60;
        if (++Step == 285)
        {
            FFileHelper::SaveStringToFile(Metrics, *(FPaths::ProjectSavedDir() / TEXT("Bench.csv")));
            PlayerOwner->ConsoleCommand(TEXT("quit"));
        }
    }
    if (Mode != 3 || Test)
        Time += Dt;
    auto Press = [this](FKey K) { return PlayerOwner->WasInputKeyJustPressed(K); };
    for (FKey Key :
         {EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right,
          EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left,
          EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_Special_Right, EKeys::Gamepad_RightTrigger})
        if (Press(Key))
            Pad = true;
    for (FKey Key : {EKeys::Tab, EKeys::SpaceBar, EKeys::Enter, EKeys::One, EKeys::Two, EKeys::Three, EKeys::P,
                     EKeys::W, EKeys::LeftMouseButton})
        if (Press(Key))
            Pad = false;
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
    if (Mode == 3)
    {
        if (Press(EKeys::Tab) && !Choosing)
        {
            EditKeys = !EditKeys;
            KeyMessage.Empty();
        }
        if (EditKeys && !Test)
        {
            ChangeKeys();
            Show();
            return;
        }
    }
    bool ExitKey = Press(EKeys::Escape);
    if (ExitKey && Mode != 1)
        PlayerOwner->ConsoleCommand(TEXT("quit"));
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
        if (Mode == 2 && Press(EKeys::R))
        {
            ReplaySeed = true;
            BeginRound(Choice);
        }
        if (Mode == 2 && (Press(EKeys::Enter) || Press(EKeys::Gamepad_FaceButton_Bottom)))
            BeginRound(Choice);
        if (Mode == 1)
        {
            float Remaining = Test ? Dt : FMath::Min(.25f, GetWorld()->GetDeltaSeconds());
            while (Remaining > 0 && Mode == 1)
            {
                float Slice = FMath::Min(.05f, Remaining);
                Play(Slice);
                Remaining -= Slice;
            }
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
            V Eye = P + AimCamera.RotateVector(V(-237, 64 * ShoulderSide, 183));
            Eye.X = FMath::Min(786., Eye.X);
            // 薄い壁・窓枠の角を固定間隔のサンプリングですり抜けないようにする。
            const V Pivot = P + V(0, 0, 173);
            const V Ray = Eye - Pivot;
            const double Limit=WardCamera::Allowed(Pivot.X,Pivot.Y,Ray.X,Ray.Y);
            ArmLength=float(WardCamera::Approach(ArmLength,Limit,Dt));
            Eye = Pivot + Ray * ArmLength;
            Cam->GetCameraComponent()->SetFieldOfView(ViewFov);
            Cam->SetActorLocationAndRotation(Eye, (P + AimCamera.RotateVector(V(485, 0, 106)) - Eye).Rotation() +
                                                      R(CamPitch, 0, 0));
        }
        else
        {
            Cam->GetCameraComponent()->SetFieldOfView(78 * Zoom);
            Cam->SetActorLocationAndRotation(
                {-756 + P.X * .80f, P.Y * .79f, 725 + Shake * 55 * ShakeLevel * (Options[16] ? 0.f : 1.f) * FMath::Sin(Time * 63)}, R(-39, 0, 0));
        }
        if (Mode > 1 && (Press(EKeys::B) || Press(EKeys::Gamepad_FaceButton_Right)))
        {
            BeginRound(0);
            EndCall(-1);
            ShoulderView = false;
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
            bool Obscures = ShoulderView && (i == 0 ? ArmLength < .32f : V::Dist2D(Actor.P, Eye) < 78);
            Actor.Body->SetActorHiddenInGame(Private(i) || Obscures);
        }
    }
    Dividers->SetActorHiddenInGame(!Mode);
    Dividers->SetActorScale3D(V(1, 1, ShoulderView ? 1 : .23));
    for (int J = 0; J < (Mode ? 6 : Lineup ? 4 : 3); J++)
        AnimateFace(J);
    Ceiling->SetActorHiddenInGame(!Mode || !ShoulderView);
    UpdateAtmosphere();
    Show();
    if (LastDrawnMode != Mode)
    {
        if (LastDrawnMode >= 0 && (LastDrawnMode == 0 || Mode == 0))
            TransitionFade = .22f;
        LastDrawnMode = Mode;
    }
    if (!Test && !Options[16] && TransitionFade > 0)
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
        if (CallState == 2 && Mode == 1 && !HasCallShot && !FScreenshotRequest::IsScreenshotRequested())
        {
            HasCallShot = true;
            FScreenshotRequest::RequestScreenshot(TEXT("Curtain.png"), true, false);
        }
        if (Time > 44)
            PlayerOwner->ConsoleCommand(TEXT("quit"));
    }
}
