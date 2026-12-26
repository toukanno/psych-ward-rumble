#include "WardMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "DynamicRHI.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

#include "Bindings.inl"
#include "Options.inl"
static constexpr int PatientTeams[4][3]={{0,5,3},{3,5,4},{4,5,0},{5,0,4}};
static FVector DisplaySpot(int Slot,int Highlight,bool Patients,double HeadHeight,double Clock)
{
    const double Focus=Slot==Highlight?14.:0.;
    const double Side=Patients?(Slot-1.5)*68.:(Slot-1)*76.;
    return {463.-Focus,Side*(1.-Focus/(Patients?279.:312.)),
            (149.-HeadHeight)*.72+.28*FMath::Sin(Clock*2+Slot)};
}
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
namespace
{
struct FWardSurface
{
    TArray<FVector> Vertices, Normals;
    TArray<FLinearColor> Tint;
    TArray<FVector2D> UV;
    TArray<int32> Indices;
    void Row(int Width)
    {
        int N = Vertices.Num();
        if (N <= Width)
            return;
        for (int X = N - Width; X < N - 1; X++)
            Indices.Append({X - Width, X - Width + 1, X, X, X - Width + 1, X + 1});
    }
    UProceduralMeshComponent *Finish(AActor *Owner, USceneComponent *Parent, int Job, UMaterialInstanceDynamic* Shared=nullptr, double Scale=1.)
    {
        auto Mesh = NewObject<UProceduralMeshComponent>(Owner);
        Mesh->SetupAttachment(Parent);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if(Shared){
            // UV1 samples the uniform. Continue the head's micro-normal field and
            // tangent frame from its exact 50-vertex ring over the collar.
            TArray<FVector2D> Pores,Depth;
            TArray<FProcMeshTangent> Basis;
            for(int K=0;K<Vertices.Num();K++){
                const V Q=Vertices[K]/Scale;
                Pores.Add({.5+Q.Y*.145*.055,(Q.Z-1031)*.145*.043});
                Depth.Add({-12.-FMath::Clamp((1031.-Q.Z)*.21,0.,8.),0.});
                const V Tangent=V::CrossProduct(V::UpVector,Normals[K]).GetSafeNormal();
                Basis.Emplace(Tangent.IsNearlyZero()?V::RightVector:Tangent,false);
            }
            Mesh->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,UV,UV,Pores,Depth,Tint,Basis,false,false);
            Mesh->SetMaterial(0,Shared);
        }else{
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
#include "Wardrobe.inl"
#include "Fingers.inl"
void AnatomySection(AActor *Owner, USceneComponent *Parent, int Job, int Portrait, int Section, int Lo, int Hi, V Pivot,
                    double Scale, FContender *Rigged = nullptr, V Elbow = V::ZeroVector)
{
    const double Center = Job == 2 ? 326 : Job == 1 ? 343 : 340;
    const int Cols = Section == 0 ? 25 : 18;
    const bool ShoeSection=Section>=3 && Lo>=1130;
    const double BottomRow=Job?1224.:1225.;
    for (int Back = 0; Back <= 1; Back++)
    {
        FWardSurface Surface;
        V PalmBase=V::ZeroVector;
        double PalmU=0;
        FContender::FArmSurface Limb;
        for (const auto &Row : Anatomy)
        {
            if (Row[0] != Job || Row[1] != Section || Row[2] < Lo || Row[2] > Hi)
                continue;
            double Y = Row[2], L = Row[3 + 2 * Back], H = Row[4 + 2 * Back];
            if(!Section&&Job==2&&Y>725.)continue;
            if(Section>0&&Section<3&&Y>675.)continue;
            double Middle = Center - (Row[3] + Row[4]) * .5;
            double Width = (Row[4] - Row[3]) * .5;
            double Depth = Width, Shift = 0;
            if (!Section)
            {
                if (Y < 197)
                {
                    Depth = FMath::Min(88., Width * 1.36);
                    double Jaw = FMath::Clamp((Y - 105.) / 53., 0., 1.);
                    double Chin = FMath::Clamp((183. - Y) / 13., 0., 1.);
                    Shift = 6 + Jaw * 17;
                    if (Y > 100)
                        Depth = FMath::Lerp(44., 86. - Jaw * 19., Chin);
                    if (Y > 183)
                    {
                        Shift = FMath::Lerp(23., 0., (Y - 183.) / 14.);
                        Depth = 44.;
                    }
                }
                else{
                    // Beyond row 265 the reference stops including the sleeves.
                    // Blend the shoulder out before the atlas changes panels.
                    if(Y>=225.&&Y<270.){
                        const double Amount=FMath::SmoothStep(225.,265.,Y);
                        const double Chest=Job==2?128.:Job==1?108.:113.;
                        Width=FMath::Lerp(Width,Chest,Amount);
                        Middle*=1.-Amount;
                        const double AtlasCenter=(H+L)*.5;
                        const double PanelHalf=FMath::Lerp((H-L)*.5,Chest,Amount);
                        L=AtlasCenter-PanelHalf;
                        H=AtlasCenter+PanelHalf;
                    }
                    Depth = FMath::Min(87., Width * .76);
                    if(Y>=270.){
                        const double Drape=FMath::SmoothStep(280.,400.,Y)*(1.-FMath::SmoothStep(550.,610.,Y));
                        Depth+=Drape*(2.3*FMath::Sin(Y*.096)+1.4*FMath::Sin(Y*.174));
                    }
                }
            }
            else if (Section >= 3)
            {
                Depth = Width * 1.12;
                if (ShoeSection){
                    // Build a flat outsole and a round toe; texture rows retain
                    // the photographs of each pair of shoes and their laces.
                    double Toe=FMath::SmoothStep(1154.,1213.,Y);
                    Depth=FMath::Lerp(36.,Job?90.:86.,Toe);
                    Shift=44.*Toe;
                    double Rim=FMath::SmoothStep(BottomRow-13.,BottomRow-8.,Y);
                    Depth+=2.*Rim;
                    Width=FMath::Lerp(30.,Job?36.:35.,Toe)+1.5*Rim;
                    Middle=(Section==3?1.:-1.)*87.;
                }else if(Y>1050){
                    const double T=FMath::SmoothStep(1050.,1150.,Y);
                    Middle=FMath::Lerp(Middle,(Section==3?1.:-1.)*87.,T);
                }
            }
            else{
                const double Cuff=Job==1?355.:Job==0?598.:611.;
                const double Rim=FMath::Exp(-FMath::Square((Y-Cuff)/6.));
                if(Y<310.){
                    const double T=FMath::SmoothStep(240.,310.,Y);
                    Middle*=.935+.065*T;
                    Depth=FMath::Lerp(33.,Width*1.15,T);
                    Width=FMath::Lerp(19.,Width,T);
                }
                if(Y>=620.){
                    const double Palm=FMath::SmoothStep(620.,660.,Y);
                    const double Size=Rigged?Rigged->PalmFactor:1.;
                    Width=FMath::Lerp(Width,9.5*Size,Palm);
                    Depth=FMath::Lerp(FMath::Min(20.,Depth*1.17),25.*Size,Palm);
                    if(Y==675.){
                        PalmBase=V(0,Middle,1231.-Y)*Scale-Pivot;
                        PalmU=(L+H)*.5;
                    }
                }
                Width+=2.6*Rim;
                Depth+=2.6*Rim;
            }
            if(Portrait==5 && !Job && Section<3){
                const double Fit=FMath::SmoothStep(219.,260.,Y)*(1.-FMath::SmoothStep(340.,550.,Y));
                if(!Section){Width*=1.-.075*Fit;Depth*=1.-.042*Fit;}
                else Middle-=FMath::Sign(Middle)*8.*Fit;
            }
            if (!Section && Lo > 0 && Y < 217)
            {
                double T = FMath::SmoothStep(200., 217., Y);
                Middle *= T;
                Width = FMath::Lerp(Portrait == 3 ? 32. : 28., Width, T);
                Depth = FMath::Lerp(30., Depth, T);
                Shift = -6 * (1 - T);
            }
            for (int I = 0; I <= Cols; I++)
            {
                double Angle = PI * (double(I) / Cols - .5 + Back), C = FMath::Cos(Angle), S = FMath::Sin(Angle);
                double X = Depth * C + Shift;
                if (!Section && Y < 187 && Lo == 0 && C > 0)
                {
                    double Nose = FMath::Exp(-FMath::Square((Y - 125) / 19.) - FMath::Square(S / .145));
                    double Brow = FMath::Exp(-FMath::Square((Y - 87) / 13.));
                    X += 14 * Nose + 3 * Brow;
                }

                const double Z=ShoeSection?(BottomRow-Y)*81./(BottomRow-1150.):1231.-Y;
                V Position = V(X, Middle + Width * S, Z) * Scale;
                Surface.Vertices.Add(Position - Pivot);
                if (!Section)
                {
                    double Shade = 1. - FMath::SmoothStep(190., 232., Y);
                    double CenterSkin = 1. - FMath::SmoothStep(.35, .91, FMath::Abs(S));
                    double Chest = (1. - FMath::SmoothStep(221., 290., Y)) * CenterSkin;
                    double Dark = Portrait == 3 ? .37 : Portrait == 4 ? .20 : .10;
                    float Gain = (1. - Shade * .31) * (1. - Dark * FMath::Max(Shade, Chest));
                    Surface.Tint.Add(FLinearColor(Gain, Gain * (1. - .06 * Shade), Gain * (1. - .05 * Shade), 1));
                }
                double Up = !Section && Y < 78 ? (78 - Y) / 47. : 0.;
                Surface.Normals.Add(V(C, S * Depth / FMath::Max(1., Width), Up).GetSafeNormal());
                double Edge = FMath::Min(6., (H - L) * .32);
                // The coat hem is a separate moving layer. Sample the dark
                // trousers under the entire hem rather than painting it twice.
                const double AtlasY=Job==2&&Section>=3&&Y<780.?770.+(Y-719.)*10./61.:Y;
                // Share the head rim sample, then return to the uniform at
                // the next body ring without spanning the atlas gutter.
                if (!Section && Lo==200 && Y==200 && !Back)
                    Surface.UV.Add({((Row[3]+Row[4])*.5-S*(Row[4]-Row[3])*.24)/1254.,200.5/1254.});
                else
                    Surface.UV.Add({((H + L) * .5 + (Back ? S : -S) * ((H - L) * .5 - Edge)) / 1254., (AtlasY + .5) / 1254.});
            }
            Surface.Row(Cols + 1);
        }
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
                Surface.Tint.Add(FLinearColor::White);
            for (int I = 0; I < Cols; I++)
            {
                int A = Offset + I;
                if (Offset)
                    Surface.Indices.Append({Start, A, A + 1});
                else
                    Surface.Indices.Append({Start, A + 1, A});
            }
        }
        if(!Back&&Rigged&&Section>=1&&Section<=2&&PalmU>0)
            MakeDigits(Surface,Limb,PalmBase,Scale,Rigged->PalmFactor,PalmU,Section-1);
        auto Mesh = Surface.Finish(Owner,Parent,Job,!Section&&Rigged?Rigged->SkinDetail:nullptr,Scale);
        if(!Section&&Rigged){
            Rigged->Torso[Back]=Mesh;
            if(Job==2){
                Rigged->HemBind[Back]=Surface.Vertices;
                Rigged->HemPose[Back]=Surface.Vertices;
            }
            if(!Back)DressFront(Owner,Parent,*Rigged,Surface,Cols+1,Scale);
        }
        if(Rigged&&ShoeSection){
            Rigged->Shoes[Section-3][Back]=Mesh;
            for(const V& Q:Surface.Vertices)Rigged->SoleHull[Section-3].Add(Q);
        }else if (Rigged && Section)
        {
            auto &Arm = (Section>=3?Rigged->Trousers:Rigged->Sleeves).AddDefaulted_GetRef();
            Arm=MoveTemp(Limb);
            Arm.Mesh = Mesh;
            Arm.Side = Section>=3?Section-3:Section-1;
            Arm.Pivot = Elbow - Pivot;
            Arm.Rest = MoveTemp(Surface.Vertices);
            Arm.Normal = MoveTemp(Surface.Normals);
            Arm.UV = MoveTemp(Surface.UV);
            Arm.Current = Arm.Rest;
            Arm.Directions = Arm.Normal;
            for (V Pos : Arm.Rest)
                Arm.Weights.Add(FMath::SmoothStep(-6., 6., Arm.Pivot.Z - Pos.Z));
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
    uint64 Key = Color + ((uint64)(Glow * 100) << 24);
    auto &M = Paints.FindOrAdd(Key);
    if (!M)
    {
        M = UMaterialInstanceDynamic::Create(Base, this);
        auto Tint = Pig(Color);
        M->SetVectorParameterValue(TEXT("Paint"), Tint);
        M->SetVectorParameterValue(TEXT("Glow"), Tint * (Glow + .165f));
        M->SetScalarParameterValue(TEXT("Steel"), Color == Steel ? .78f : .03f);
        M->SetScalarParameterValue(TEXT("Finish"), Color == Steel                           ? .19f
                                                   : Color == 0xa4aba0 || Color == 0xabb3a9 ? .27f
                                                                                            : .38f);
    }
    C->SetMaterial(0, M);
    C->SetCastShadow(!Glow && A != Ceiling);
    C->RegisterComponent();
    return C;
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
    auto &Post = Camera->PostProcessSettings;
    Post.bOverride_BloomIntensity = true;
    Post.BloomIntensity = .38f;
    Post.bOverride_VignetteIntensity = true;
    Post.VignetteIntensity = .43f;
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
    for (int X = -16; X < 10; X++)
        for (int Y = -14; Y < 14; Y++)
            B({X * 100. + 50, Y * 100. + 50, -3}, {99.8f, 99.8f, 6}, (X + Y) % 2 ? 0xa4aba0 : 0xabb3a9);
    B({0, 0, 1185}, {2500, 2900, 10}, 0x405164);
    for (int S : {-1, 1})
    {
        double Y = S * 1350.;
        B({-260, Y, 360}, {2730, 24, 730}, 0xdedbd1);
        B({0, Y - S * 14, 72}, {2400, 6, 144}, 0x949f86);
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
            B({X, W, 72}, {109, 216, 20}, Snow);
            B({X, W - S * 35, 86}, {110, 136, 12}, 0x98b1b5);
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
            Light({X + 560, Y - S * 156, 262}, 0x93c3ff, 2400, 590, false);
        }
    }
    for (int J = -1; J < 2; J++)
        Window({-1550, J * 885. + 443, 0}, {-1550, J * 885. - 443, 0});
    B({-1558, 0, 520}, {12, 2810, 402}, 0xaab3af);
    Ceiling = Root();
    Ceiling->SetActorHiddenInGame(true);
    Part(Ceiling, {-250, 0, 367}, {2740, 2780, 10}, 0xd6d7ce);
    for (int J = -13; J <= 9; J++)
        Part(Ceiling, {J * 108., 0, 361}, {1, 2690, 2}, 0x9c9f99);
    for (int K = -12; K <= 12; K++)
        Part(Ceiling, {-250, K * 108., 361}, {2580, 1, 2}, 0x9c9f99);
    for (int J = -3; J <= 1; J++)
        for (int K = -2; K <= 2; K++)
        {
            V Mid(J * 432. + 54., K * 540. + 54., 357.);
            Part(Ceiling, Mid, {46, 154, 6}, 0xb6b9bc);
            Part(Ceiling, Mid - V(0, 0, 4), {42, 150, 4}, 0x71828c);
            for (int U : {-1, 1})
                Part(Ceiling, Mid + V(U * 9., 0, -7), {14, 143, 3}, 0xf7faff, 0, 3.8f);
            if (J % 2 == 0)
            {
                Part(Ceiling, Mid + V(108, 0, 0), {54, 54, 7}, Steel);
                for (int H = -5; H <= 5; H++)
                    Part(Ceiling, Mid + V(108. + H * 4., 0, -4), {2, 45, 2}, Ink);
            }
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

    for (int X = -1; X <= 1; X++)
        for (int J = -1; J <= 1; J++)
        {
            double U = X * 606., Y = J * 808.;
            B({U, Y, 1069}, {180, 53, 9}, Ink);
            B({U, Y, 1062}, {170, 44, 6}, Snow, 0, 6);
            Light({U, Y, 408}, J < 0 ? 0xffebd7 : J > 0 ? 0xc9eeff : 0xf2faff, 7200, 1040, J == 0 || X == 0);
        }

    BuildBays();
    for (int K = 0; K < 3; K++)
        Make(K, K);
    Light({-320, -130, 244}, 0xffdfbb, 5400, 720, false);
    Light({-230, 340, 278}, 0xb5ebff, 2850, 610, false);
    Light({191, 22, 252}, 0xffead3, 3800, 575, false);
    Test =
        FParse::Param(FCommandLine::Get(), TEXT("WardTest")) || FParse::Param(FCommandLine::Get(), TEXT("WardBench"));
    Preferences(false);
    KeyMap(true);
}
void FContender::SkinArms()
{
    for (auto &Arm : Sleeves)
    {
        FQuat Bend = Elbows[Arm.Side]->GetRelativeRotation().Quaternion();
        for (int i = 0; i < Arm.Rest.Num(); i++)
        {
            float W = Arm.Weights[i];
            if (W <= 0)
                continue;
            auto Q = W >= 1 ? Bend : FQuat::Slerp(FQuat::Identity, Bend, W);
            const double Offset=Arm.Pivot.Z-Arm.Rest[i].Z;
            const double Twist=FMath::SmoothStep(0.,164.*AvatarScale,Offset)*WristTwist[Arm.Side];
            if(FMath::Abs(Twist)>.001){
                const FVector Axis=FVector(0.,Arm.Side?-.25:.25,-1.).GetSafeNormal();
                Q=Q*FQuat(Axis,FMath::DegreesToRadians(Twist));
            }
            FVector Point=Arm.Rest[i],Direction=Arm.Normal[i];
            if(Arm.FirstDigit!=INDEX_NONE&&i>=Arm.FirstDigit){
                const float Weight=Grip[Arm.Side];
                Point=FMath::Lerp(Point,Arm.Folded[i-Arm.FirstDigit],Weight);
                Direction=FMath::Lerp(Direction,Arm.FoldNormals[i-Arm.FirstDigit],Weight).GetSafeNormal();
            }
            Arm.Current[i] = Arm.Pivot + Q.RotateVector(Point - Arm.Pivot);
            Arm.Directions[i] = Q.RotateVector(Direction);
        }
        Arm.Mesh->UpdateMeshSection_LinearColor(0, Arm.Current, Arm.Directions, Arm.UV, {}, {}, false);
    }
}
void FContender::SkinLegs()
{
    for(auto& Trouser:Trousers){
        const FQuat Bend=Knees[Trouser.Side]->GetRelativeRotation().Quaternion();
        for(int i=0;i<Trouser.Rest.Num();i++){
            const float W=Trouser.Weights[i];
            if(W<=0)continue;
            const FQuat Twist=W>=1?Bend:FQuat::Slerp(FQuat::Identity,Bend,W);
            Trouser.Current[i]=Trouser.Pivot+Twist.RotateVector(Trouser.Rest[i]-Trouser.Pivot);
            Trouser.Directions[i]=Twist.RotateVector(Trouser.Normal[i]);
        }
        Trouser.Mesh->UpdateMeshSection_LinearColor(0,Trouser.Current,Trouser.Directions,Trouser.UV,{}, {},false);
    }
}
#include "Locomotion.inl"
#include "Misc/FileHelper.h"
#include "PortraitUV.inl"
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
            Positions.Add(V(X, Y, Z));
        }
        for (int32 I = 0; I < Num; I++)
        {
            int32 A, B, C;
            File << A << B << C;
            if (A >= 0 && B >= 0 && C >= 0 && A < Count && B < Count && C < Count &&
                FMath::Min3(Positions[A].Z, Positions[B].Z, Positions[C].Z) > 145.5)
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
    int ID = F.Portrait;
    double Width = ID == 3 ? 1.11 : ID == 4 ? 1.02 : (ID == 1 || ID == 5) ? .96 : 1.02;
    double Height = ID == 3 ? .98 : ID == 4 ? 1.065 : 1.;
    F.Skin = NewObject<UProceduralMeshComponent>(F.Body);
    F.Skin->SetupAttachment(F.Head);
    F.Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TArray<int32> Indices;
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
    for (auto Triangle : Source.Faces)
    {
        if (Triangle.X >= 8243)
            continue;
        bool Globe = Triangle.X >= 7799;
        const V Midpoint=(Source.Positions[Triangle.X]+Source.Positions[Triangle.Y]+Source.Positions[Triangle.Z])/3.;
        const double TempleBand=FMath::SmoothStep(4.6,6.,FMath::Abs(Midpoint.X))*
            FMath::SmoothStep(150.,153.,Midpoint.Z)*(1.-FMath::SmoothStep(159.,162.,Midpoint.Z));
        const bool Back=Midpoint.Y<2.+2.7*TempleBand;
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
                V Norm = V(Delta.Y, Delta.X, Delta.Z).GetSafeNormal();
                V P = V(Q.Y - 2.7, Q.X * Width * .97, (Q.Z - 147) * Height + .63) * Scale / .145;
                int Index = F.Neutral.Add(P);
                F.Normal.Add(Norm);
                F.BindPose.Add(Q);
                F.BindIndices.Add(N);
                F.Muscles.Add(FVector4f(0, 0, 0, Q.Z));
                F.FaceUV.Add({0, 0});
                F.CollarUV.Add({0, 0});
                F.Pores.Add({0, 0});
                F.DepthUV.Add({0,0});
                F.Complexion.Add(FLinearColor::White);
                F.NeckWeight.Add(0);
                int J = F.EyeIndices.Add(Index);
                EyeTris.Add(J);
                EyeSeen.Add(N, J);
                F.EyeNormals.Add(Norm);
                F.EyeCenters.Add(P - Norm * (1.39 * Scale / .145));
                double Radius = ID == 3 ? .585 : ID == 1 ? .61 : .60;
                double D = FMath::Sqrt(Delta.X * Delta.X + Delta.Z * Delta.Z);
                F.IrisUV.Add({.5 - Delta.X / (2. * Radius), .5 - (Delta.Z - .035) / (2. * Radius)});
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
                P = V(30 * FMath::Cos(A) - 6, (ID == 3 ? 32. : 28.) * FMath::Sin(A), -5) * .145;
            }
            double C = FMath::Cos(A), S = FMath::Sin(A);
            // Keep both sides of each triangle inside the same photograph.
            double L = Collar[3], H = Collar[4];
            double Mix = Locked ? 1. : 1. - FMath::SmoothStep(147.7, 151.4, Z);
            Mix *= Locked ? 1. : 1. - FMath::SmoothStep(5.8, 9.8, Q.Y);
            double Shade = 1. - FMath::SmoothStep(190., 232., 200.);
            double Gain =
                (1. - .31 * Shade) * (1. - (ID == 3   ? .37
                                            : ID == 4 ? .2
                                                      : .10) *
                                               FMath::Max(Shade, 1. - FMath::SmoothStep(.35, .91, FMath::Abs(S))));
            // Neck compensation must be independent of albedo blending.
            F.NeckWeight.Add(Mix);
            if (Locked) F.RimVertices.Add(F.Neutral.Num());
            // UV1 stays on one continuous skin strip. Never interpolate across
            // the empty background separating the two source photographs.
            const double Patch=Locked?0.:FMath::SmoothStep(4.2,6.,FMath::Abs(Side))*
                FMath::SmoothStep(2.6,4.35,Q.Y)*(1.-FMath::SmoothStep(5.4,8.8,Q.Y))*
                FMath::SmoothStep(148.,152.,Z)*(1.-FMath::SmoothStep(159.,162.,Z));
            const double SampleWidth=(H-L)*.24;
            F.CollarUV.Add({((H+L)*.5-S*SampleWidth)/1254.,200.5/1254.});
            Mix=FMath::Max(Mix,Patch);
            if (ID==2 && !Locked)
                Mix=FMath::Max(Mix,(1.-FMath::SmoothStep(151.8,154.4,Z))*(1.-FMath::SmoothStep(2.,5.,Q.Y)));
            Gain=FMath::Lerp(Gain,ID==2?.83:.66,Patch);
            if (!Locked)
            {
                double Taper = (1. - FMath::SmoothStep(147., 151.3, Z)) * (1. - FMath::SmoothStep(5.2, 8., Q.Y));
                P.Y = FMath::Lerp(P.Y, (ID == 3 ? 4.5 : 3.96) * S, Taper);
                P.X = FMath::Lerp(P.X, 4.1 * C - .96, Taper);
            }
            // LOD2 keeps the teeth and gum meshes separate from facial skin.
            F.DepthUV.Add({Locked?-12.:Q.Y,N<5999 ? 0. : N<7567 ? -1. : 1.});
            F.Pores.Add({.5 + (Locked?P.Y:Side) * .055, Locked?0.:(Z - 145.) * .043});
            // Let the actual helix and concha cast their own highlights instead
            // of stretching the photographed ear across adjacent triangles.
            const double Ear=FMath::SmoothStep(6.35,7.35,FMath::Abs(Side))*
                FMath::SmoothStep(153.,155.3,Z)*(1.-FMath::SmoothStep(160.5,162.4,Z))*
                (1.-FMath::SmoothStep(3.7,5.6,Q.Y))*FMath::SmoothStep(-2.,-.2,Q.Y);
            Gain=FMath::Lerp(Gain,.49+.47*FMath::SmoothStep(7.,9.,FMath::Abs(Side)),Ear);
            F.Complexion.Add(FLinearColor(Gain, Gain*(1.-.06*Shade-.09*Ear), Gain*(1.-.05*Shade-.12*Ear), FMath::Max(Mix,Ear)));
            P *= Scale / .145;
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
            // Align the photographed lip seam to the actual neutral contact
            // curve. Continuous UVs prevent stair steps between 2 mm atlas rows.
            double PhotoY=Row[0]+.5;
            if(!Back&&N<5999){
                const double Mask=FMath::SmoothStep(9.3,11.,Q.Y)*
                    (1.-FMath::SmoothStep(2.15,4.1,FMath::Abs(Side)))*
                    (1.-FMath::SmoothStep(.48,1.55,FMath::Abs(Z-153.5)));
                constexpr double Cx[]={347.5,463.,327.,452.,451.,461.};
                constexpr double Cy[]={151.,621.,157.8,600.,599.5,639.};
                constexpr double RiseAtEdge[]={.2,-15.,1.,5.,6.,-19.};
                constexpr double Half[]={15.,79.,16.5,82.,77.,84.};
                const double D=FMath::Min(1.1,FMath::Abs(Side)*.5);
                const double Seam=153.49+.022*D-.13*D*D*D*D;
                const double RowAtLip=Cy[ID]+RiseAtEdge[ID]*D*D;
                U=FMath::Lerp(U,Cx[ID]-Side*Half[ID]*.5,Mask);
                PhotoY=FMath::Lerp(PhotoY,RowAtLip+.5+(Seam-Z)*(ID==0||ID==2?7.6:34.),Mask);
                if(Z<153.&&Q.Y>0.){
                    const double Under=FMath::SmoothStep(3.,5.8,FMath::Abs(Side))*(1.-FMath::SmoothStep(151.,153.,Z));
                    U=FMath::Lerp(U,FMath::Clamp(U,Left+.16*(Right-Left),Right-.16*(Right-Left)),Under);
                }
            }
            // Use depth on the sides of the face instead of stretching one column over the ear.
            double Temple = FMath::SmoothStep(5.1, 7.15, FMath::Abs(Side)) * FMath::SmoothStep(148., 154., Z) *
                            (1. - FMath::SmoothStep(161., 165., Z));
            double Arc = FMath::Clamp((Back ? Q.Y + 6.8 : 10.8 - Q.Y) / (Back ? 11.55 : 8.8), 0., 1.);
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
                FMath::Lerp(Radial, V(C, S * 30 / (ID == 3 ? 32. : 28.), 0).GetSafeNormal(), Mix).GetSafeNormal());
            F.FaceUV.Add(
                {U / ((ID > 2 || ID == 1) ? 1774. : 1254.), PhotoY / ((ID > 2 || ID == 1) ? 887. : 1254.)});
            double Eye = FMath::Exp(-FMath::Square((FMath::Abs(Side) - 3.15) / 1.94)) * Face;
            double Brow = Eye * FMath::Exp(-FMath::Square((Z - 162.6) / 1.16));
            double Lip =
                Face * FMath::Exp(-FMath::Square((Z - 153.5) / 1.15) - FMath::Square((FMath::Abs(Side) - 2.1) / 1.6));
            F.Muscles.Add(FVector4f(Eye, Brow, Lip, Z));
        }
    }
    TMap<int,V> SurfaceNormals;
    for (int J=0;J<Indices.Num();J+=3){
        const V A=F.Neutral[Indices[J]],B=F.Neutral[Indices[J+1]],C=F.Neutral[Indices[J+2]];
        V Tri=V::CrossProduct(C-A,B-A);
        for(int K=0;K<3;K++){
            int Id=Indices[J+K];
            if (F.BindPose[Id].Z>149.)
                SurfaceNormals.FindOrAdd(F.BindIndices[Id],V::ZeroVector)+=Tri;
        }
    }
    for(int J=0;J<F.Normal.Num();J++){
        V Q=F.BindPose[J];
        if (const V* Local=SurfaceNormals.Find(F.BindIndices[J])){
            double Strength=.78*FMath::SmoothStep(6.65,7.65,FMath::Abs(Q.X))*
                FMath::SmoothStep(153.,155.,Q.Z)*(1.-FMath::SmoothStep(160.,162.,Q.Z))*
                (1.-FMath::SmoothStep(3.8,5.5,Q.Y));
            // Restore the planes of the cheeks, nose and eye sockets. The
            // photo already contains some lighting, so keep a soft normal.
            const double Plane=FMath::SmoothStep(4.2,8.,Q.Y)*FMath::SmoothStep(149.5,153.,Q.Z)*
                               (1.-FMath::SmoothStep(164.,167.,Q.Z));
            Strength=FMath::Max(Strength,.57*Plane);
            V N=Local->GetSafeNormal();
            if(V::DotProduct(N,F.Normal[J])<0)N=-N;
            F.Normal[J]=FMath::Lerp(F.Normal[J],N,Strength).GetSafeNormal();
        }
    }
    TArray<FProcMeshTangent> FaceTangent;
    FaceTangent.Reserve(F.Normal.Num());
    for(const V& Normal:F.Normal){
        const V Right=V::CrossProduct(V::UpVector,Normal).GetSafeNormal();
        FaceTangent.Emplace(Right.IsNearlyZero()?V::RightVector:Right,false);
    }
    F.Skin->CreateMeshSection_LinearColor(0, F.Neutral, Indices, F.Normal, F.FaceUV, F.CollarUV, F.Pores, F.DepthUV,
                                          F.Complexion, FaceTangent, false, false);
    F.Skin->SetMaterial(
        0, LoadObject<UMaterialInterface>(
               nullptr, *(ID == 1 || ID == 5 ? FString::Printf(TEXT("/Game/Real/M_Portrait%d.M_Portrait%d"), ID, ID)
                                             : FString::Printf(TEXT("/Game/Real/M_Dermis%d.M_Dermis%d"), ID, ID))));
    TArray<V> Globes;
    for (auto N : F.EyeIndices)
        Globes.Add(F.Neutral[N]);
    F.Skin->CreateMeshSection_LinearColor(1, Globes, EyeTris, F.EyeNormals, F.IrisUV, F.WhiteUV, {}, {}, F.EyeTint, {},
                                          false);
    F.Skin->SetMaterial(1, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real/M_Cornea.M_Cornea")));
    if(!FParse::Param(FCommandLine::Get(), TEXT("WardPlainSkin"))){
        const FString Path=FString::Printf(TEXT("/Game/Real/M_WardSkin%d.M_WardSkin%d"),ID,ID);
        if(auto Base=LoadObject<UMaterialInterface>(nullptr,*Path)){
            F.SkinDetail=UMaterialInstanceDynamic::Create(Base,F.Skin);
            const FString Atlas=FString::Printf(TEXT("/Game/Real/Scan%d.Scan%d"),F.Job,F.Job);
            if(auto Uniform=LoadObject<UTexture2D>(nullptr,*Atlas))
                F.SkinDetail->SetTextureParameterValue(TEXT("Uniform"),Uniform);
            F.Skin->SetMaterial(0,F.SkinDetail);
        }
        if(auto Cornea=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Real/M_WardEye.M_WardEye")))
            F.Skin->SetMaterial(1,Cornea);
    }
    F.Skin->RegisterComponent();
    if (!FParse::Param(FCommandLine::Get(), TEXT("WardNoHair")))
        if (auto Asset =
                LoadObject<UGroomAsset>(nullptr, ID == 5 ? TEXT("/Game/Real/MisakiBob.MisakiBob")
                                                         : *FString::Printf(TEXT("/Game/Real/Hair%d.Hair%d"), ID, ID)))
        {
            auto Hair = NewObject<UGroomComponent>(F.Body);
            Hair->SetupAttachment(F.Head);
            Hair->SetRelativeScale3D(V(Scale / .145));
            Hair->SetGroomAsset(Asset);
            if (FParse::Param(FCommandLine::Get(), TEXT("WardProfile")))
                Hair->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Real/M_Fibre1.M_Fibre1")));
            Hair->RegisterComponent();
        }
    return true;
}
#include "Footing.inl"
void ApplyMotion(FContender &F, int I, double Speed, float Dt, V Aim, V Travel)
{
    // Use measured travel after collision, expressed in the actor's aim frame.
    const V Heading=Aim.GetSafeNormal2D(),Motion=Travel.GetSafeNormal2D();
    const float Forward=V::DotProduct(Heading,Motion);
    const float Lateral=Heading.X*Motion.Y-Heading.Y*Motion.X;
    const float Heat=FMath::Clamp(float((Speed-90.)/300.),0.f,1.f);
    F.Flush=FMath::FInterpTo(F.Flush,Heat,Dt,Heat>F.Flush?.55f:.27f);
    F.Blend=FMath::FInterpTo(F.Blend,FMath::SmoothStep(12.f,116.f,float(Speed)),Dt,11);
    F.RunWeight=FMath::FInterpTo(F.RunWeight,FMath::SmoothStep(185.f,365.f,float(Speed)),Dt,8);
    F.ForwardWeight=FMath::FInterpTo(F.ForwardWeight,Forward,Dt,12);
    F.SideWeight=FMath::FInterpTo(F.SideWeight,Lateral,Dt,12);
    F.BreathPhase=FMath::Fmod(F.BreathPhase+Dt*(1.7f+.8f*F.Flush),2.f*float(PI));
    // Advance by real displacement so a blocked capsule takes no step.
    // Scale the stride by leg length and shorten it while strafing.
    const double Length=(110.+51.*FMath::SmoothStep(185.,365.,Speed))*
        (F.AvatarScale/.145)*(1.-.35*FMath::Abs(double(Lateral)));
    F.CycleLength=Length;
    const double Advance=Speed<12.?0.:Travel.Size2D()/Length;
    F.Step=FMath::Frac(F.Step+Advance);
    F.Walk=FMath::Frac(float(F.Walk+Advance*(F.ForwardWeight<-.35f?-1.:1.)+1.));
    auto Sample=[&](const auto& Cycle,int K){
        const int Count=UE_ARRAY_COUNT(Cycle);
        const float Phase=F.Walk*Count;
        const int N=FMath::Clamp(int(Phase),0,Count-1);
        return FMath::Lerp(Cycle[N][K], Cycle[(N+1)%Count][K],Phase-N);
    };
    auto Channel=[&](int K){
        return FMath::Lerp(Sample(WalkCycle,K),Sample(RunCycle,K),F.RunWeight)*F.Blend;
    };
    for(int K=0;K<2;K++){
        int J=4*(1-K);
        V Shoulder=F.Arms[K]->GetRelativeLocation();
        Shoulder.Z=F.ShoulderRest+.42*(1.-F.Blend)*FMath::Sin(F.BreathPhase+I*.71);
        F.Arms[K]->SetRelativeLocation(Shoulder);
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
    for(int K=0;K<2;++K){
        const float Sign=K?-1.f:1.f;
        const float Target=Sign*(9.f*F.Blend+16.f*FMath::Clamp(F.Fire*4.f,0.f,1.f));
        const float Hold=F.Dash>0?.74f:K==0&&F.Charging?.92f:0.f;
        F.Grip[K]=FMath::FInterpTo(F.Grip[K],Hold,Dt,Hold>0?20.f:32.f);
        F.WristTwist[K]=FMath::FInterpTo(F.WristTwist[K],Target,Dt,14.f);
    }
    F.SkinArms();
    const R Facing(-2.6*F.ForwardWeight*F.Blend,Aim.Rotation().Yaw+Channel(10)*.6,
                   Channel(9)*.16-1.6*F.SideWeight*F.Blend);
    PlaceFeet(F,Facing,Travel,Dt,Channel(8)*.31);
    F.SkinLegs();
    if(F.Job==2){
        const double Wave=FMath::Sin(2.*PI*(F.Step-.09))*F.Blend;
        for(int Back=0;Back<2;++Back){
            auto& Pose=F.HemPose[Back];
            if(Pose.IsEmpty())continue;
            for(int N=0;N<Pose.Num();++N){
                const V Q=F.HemBind[Back][N];
                const double Weight=1.-FMath::SmoothStep(506.,625.,Q.Z/F.AvatarScale);
                const double Flank=FMath::Clamp(Q.Y/(140.*F.AvatarScale),-1.,1.);
                Pose[N]=Q+V(Weight*(2.7*Wave*Flank-F.Blend),Weight*Wave*.75,Weight*.54*FMath::Abs(Wave));
            }
            F.Torso[Back]->UpdateMeshSection_LinearColor(0,Pose,{},{},{},{},false);
        }
    }
}
} // namespace
#if WITH_EDITOR
namespace
{
    struct FStudyFrame
    {
        bool Enabled=false;
        double Smile=0.,Brow=0.,Jaw=0.,Lid=0.;
    };
    FStudyFrame StudyFrame;
}
#endif
void AWardHUD::AnimateFace(int I, const FRotator* Probe)
{
    auto &F = People[I];
    if (!F.Skin || F.Wait > 0 || Mode == 3 || Time - F.LastFace < .033f)
        return;
    F.LastFace = Time;
    double Phase = Time + I * .827 + F.Portrait * .217;
    double Blink = FMath::Clamp(1. - FMath::Abs(FMath::Fmod(Phase, 3.48 + .13 * I) - 1.2) * 9., 0., 1.);
    double Hurt = FMath::Clamp(double(F.Impact) / .21, 0., 1.);
    double BrowLift = .26 * FMath::Sin(Phase * 1.9) - .60 * Hurt;
    double Exhale = .5 + .5 * FMath::Sin(Phase * (Mode ? 4. : 1.86));
    double Exert = FMath::Clamp((F.Fire - (I ? .68 : .44)) * 4., 0., 1.);
    double Squint = FMath::Max(.17, FMath::Max(Blink, Hurt));
    double Jaw = .012 + Exhale * .048 + Exert * .54 + Hurt * .79;
    double Smile = Mode == 2 ? (Points[F.Side] > Points[1 - F.Side] ? 1. : -.6) : .32 * FMath::Sin(Phase * 1.7) - Hurt;
    F.Head->SetRelativeRotation(Probe ? *Probe : R(1.1 * FMath::Sin(Phase * 2) + Hurt * 9, 4 * FMath::Sin(Phase * 1.05),
                                  1.4 * FMath::Cos(Phase * 1.26) + Hurt * 5));
    TArray<V> Pose = F.Neutral;
    TArray<FVector2D> UV = F.FaceUV;
    auto &Rig = Rigs[F.Portrait];
    if (!Rig)
        Rig = MakeShared<FWardRig>(F.Portrait);
    if (!F.Fitted)
    {
        Rig->PrepareMouth(F);
        for (auto &Ref : F.BindPose)
            Ref = Rig->FitRest(Ref);
        F.Fitted = true;
    }
#if WITH_EDITOR
    if(StudyFrame.Enabled){
        Squint=StudyFrame.Lid;
        Smile=StudyFrame.Smile/.59;
        Jaw=StudyFrame.Jaw/.47;
        BrowLift=StudyFrame.Brow;
        Hurt=Exert=0;
    }
#endif
    bool Solved =
        Rig->Solve(F, Pose, Squint, BrowLift - .54 * Exert, Smile * .59, Jaw * .47, Hurt, I == 0 && !CaptureOff);
    if (!Solved)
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
                double Fold = W.X * Squint * FMath::Max(0., 1. - FMath::Abs(EyeZ) / 1.5);
                Pose[N].Z -= EyeZ * Fold;
                UV[N].Y -= Fold * (F.Portrait > 2 ? .054 : .009);
            }
        }
    // Keep the shared contour fixed in torso space during head turns.
    auto Undo = F.Head->GetRelativeRotation().Quaternion().Inverse();
    TArray<V> Normals = F.Normal;
    for (int N = 0; N < Pose.Num(); N++)
    {
        double Mix = F.NeckWeight[N];
        if (Mix <= 0)
            continue;
        Pose[N] = FMath::Lerp(Pose[N], Undo.RotateVector(F.Neutral[N]), Mix);
        Normals[N] = FMath::Lerp(Normals[N], Undo.RotateVector(F.Normal[N]), Mix).GetSafeNormal();
    }
    if(F.SkinDetail){
        F.SkinDetail->SetScalarParameterValue(TEXT("Smile"),F.Grin);
        F.SkinDetail->SetScalarParameterValue(TEXT("Brow"),F.Brow);
        F.SkinDetail->SetScalarParameterValue(TEXT("Flush"),F.Flush);
    }
    F.Skin->UpdateMeshSection_LinearColor(0, Pose, Normals, UV, F.CollarUV, F.Pores, F.DepthUV, F.Complexion, {}, false);
    TArray<V> Globes, Glints;
    auto Look = R(.85 * FMath::Sin(Phase * 1.6), 2.1 * FMath::Sin(Phase * 1.26) - 1.8 * FMath::Sin(Phase * 1.05), 0)
                    .Quaternion();
    for (int K = 0; K < F.EyeIndices.Num(); K++)
    {
        int N = F.EyeIndices[K];
        // Preserve the iris under the closing lid even on extreme blink input.
        const double Close=FMath::SmoothStep(.65,1.,double(F.Lids[F.BindPose[N].X>0?0:1]));
        Globes.Add(F.EyeCenters[K] + Look.RotateVector(Pose[N] - F.EyeCenters[K]) - V(.12*Close,0,0));
        Glints.Add(Look.RotateVector(F.EyeNormals[K]));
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

void AWardHUD::Make(int I, int Job)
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
    double Scale = (Job == 0 ? 177. : Job == 1 ? 165. : 181.) / 1213.;
    auto BodyRoot = A->GetRootComponent();
    F.Portrait = Job ? Job : Mode ? PatientTeams[Lead][I % 3] : PatientTeams[I][0];
    // Rotate the off-duty cast member into the second staff slot.
    if (Mode && Job && I % 3 == 2)
        F.Portrait = 12 - PatientTeams[Lead][0] - PatientTeams[Lead][1] - PatientTeams[Lead][2];
    if (Series)
        return;
    if (F.Portrait == 5)
        Scale = 164. / 1213.;
    if (F.Portrait == 3)
        Scale *= .975;
    if (F.Portrait == 4)
        Scale *= 1.018;
    F.AvatarScale=Scale;
    static constexpr double Palms[]={1.13,1.045,1.17,1.23,1.09,1.02};
    F.PalmFactor=Palms[F.Portrait];
    F.Walk = I * 7.05f / UE_ARRAY_COUNT(WalkCycle);
    F.Step=F.Walk;
    F.Head = Joint(A, BodyRoot, V(0, 0, 1036 * Scale));
    bool Ready = FitFace(F, Scale);
    AnatomySection(A, BodyRoot, Job, F.Portrait, 0, Ready ? 200 : 0, 800, V::ZeroVector, Scale, Ready?&F:nullptr);
    for (int K = 0; K < 2; K++)
    {
        double SignSide = K ? -1. : 1.;
        V Shoulder = V(0, SignSide * 123, 1231 - 276) * Scale;
        V Elbow = V(0, SignSide * 172, 1231 - 443) * Scale;
        V Hip = V(0, SignSide * 62, 1231 - 654) * Scale;
        V Knee = V(0, SignSide * 77, 1231 - 905) * Scale;
        F.ShoulderRest=Shoulder.Z;
        F.Arms[K] = Joint(A, BodyRoot, Shoulder);
        F.Elbows[K] = Joint(A, F.Arms[K], Elbow - Shoulder);
        F.Legs[K] = Joint(A, BodyRoot, Hip);
        F.Knees[K] = Joint(A, F.Legs[K], Knee - Hip);
        const V Ankle=V(0,SignSide*87.,81.)*Scale;
        F.Ankles[K]=Joint(A,F.Knees[K],Ankle-Knee);
        AnatomySection(A, F.Arms[K], Job, F.Portrait, 1 + K, 230, 750, Shoulder, Scale, &F, Elbow);
        AnatomySection(A,F.Legs[K],Job,F.Portrait,3+K,570,Job?1160:1165,Hip,Scale,&F,Knee);
        AnatomySection(A,F.Ankles[K],Job,F.Portrait,3+K,1145,1240,Ankle,Scale,&F);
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
    GuideTime=5.f;
    Choice = K;
    LookYaw = K ? -90 : 90;
    ArmLength = 1;
    ShoulderView = Options[12] != 0;
    CamPitch = ManualHold = 0;
    WallFlash=0;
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
    F.Route=FWardRoute{};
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
void AWardHUD::AdvanceMatch(float Elapsed)
{
    // Bound physics work on a stalled frame while preserving elapsed match time.
    float Remaining=FMath::Min(.25f,Elapsed);
    if (Mode==1 && !Practice) Left=FMath::Max(0.,Left-(Elapsed-Remaining));
    while(Remaining>0 && Mode==1){
        float Slice=FMath::Min(.05f,Remaining);
        Play(Slice);
        Remaining-=Slice;
    }
}
void AWardHUD::Play(float Dt)
{
    if (Mode != 1)
        return;
    WallFlash=FMath::Max(0.f,WallFlash-Dt);
    HitClock -= Dt;
    Flash -= Dt;
    UpdateCall(Dt);
    if (Mode != 1)
        return;
    if (!Practice)
        Left = Left-Dt < 1.e-5 ? 0. : Left-Dt;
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
            F.Power=FMath::Max(0.f,F.Power-Dt);
            F.Wait -= Dt;

            F.P = Constrain(F.P, F.P + F.V * Dt);
            F.V *= FMath::Exp(-Dt * 6);
            F.Body->SetActorLocation(F.P + V(0, 0, 78 + FMath::Min(120.f, (2.5f - F.Wait) * 250)));
            F.Body->AddActorLocalRotation(R(560 * Dt, 0, 260 * Dt));
            F.Body->SetActorScale3D(V(KnockScale(F.P,F.Wait,F.Body->GetActorQuat())));
            if (F.Wait <= 0)
            {
                // Keep the home lane unless occupied or under immediate attack.
                V Home=SpawnLane(I,F.Side!=0),Selected=Home;
                double BestSafety=-1;
                for(double Lane:{Home.X,0.,-422.,422.,-211.,211.,-633.,633.}){
                    V Candidate(Lane,Home.Y,0);
                    if(WallHit(Candidate,40))continue;
                    double Safety=350;
                    for(int k=0;k<6;k++){
                        if(k==I||People[k].Wait>0||Private(k))continue;
                        const double Gap=V::Dist2D(Candidate,People[k].P);
                        if(Gap<104)Safety=0;
                        if(People[k].Side!=F.Side)Safety=FMath::Min(Safety,Gap);
                    }
                    if(Safety>BestSafety){BestSafety=Safety;Selected=Candidate;}
                }
                F.P=Selected;
                F.Dash = 0;
                F.Wait = 0;
                F.SpawnAge = 0;
                F.Grounded=false;
                F.InContact[0]=F.InContact[1]=false;
                F.Blend = 0;
                F.Impact = 0;
                const R RespawnRotation(0,F.Side?-90.:90.,0);
                F.Body->SetActorLocationAndRotation(F.P,RespawnRotation);
                if(!Series){
                    PlaceFeet(F,RespawnRotation,V::ZeroVector,Dt,0.);
                    F.SkinLegs();
                }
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
                F.P = SeparateFighter(F.P,(F.P - Q.P).GetSafeNormal() * (103 - Dist) * .38f,F.Side==Q.Side);
        }
        F.Target = J;
        bool Clear = J >= 0 && D<=ThrowRange && Sight(F.P, People[J].P);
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
        if (!Escort && !Attend) {
            if (Auto && J >= 0 && Bay(F.P) != Bay(People[J].P))
                Move = FollowRoute(F.Route,F.P,People[J].P,Dt,0);
            else F.Route=FWardRoute{};
        }
        if (Escort || Attend)
        {
            V Dst = Door(CallBay);
            if (Escort)
                Dst += V(I == Couple[0] ? 55 : -55, FMath::Sign(Dst.Y) * 160, 0);
            else
                Dst.Y -= FMath::Sign(Dst.Y) * 88;
            Move = FollowRoute(F.Route,F.P,Dst,Dt,Escort ? (I==Couple[0]?1:-1) : 0);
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
                Part(A, {0, 0, 0}, {42, PillowWidth, 21}, 0xf5eee3, 1);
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
                F.Windup = CartPath(F.P,F.P,Aim) ? .29f : 0.f;
                if(F.Windup<=0){F.Power=.3f; Casts[F.Job]--;}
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
        const bool BlockedCart=(F.Dash>0 || F.Windup>0) && !CartPath(Previous,F.P,F.Drive);
        if (BlockedCart || (F.Dash > 0 && V::Dist2D(F.P, Wish) > 1))
        {
            if(BlockedCart)F.P=Previous;
            F.Windup=0;
            F.Dash = 0;
            F.V = V::ZeroVector;
            if (F.Cart)
                F.Cart->SetVisibility(false, true);
            PopSound(this, 320, 55, .13f);
        }
        if (!Series)
            ApplyMotion(F, I, FMath::Min(Speed, V::Dist2D(Previous, F.P) / FMath::Max(.0001f, Dt)), Dt, Aim, F.P-Previous);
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
            S.Distance+=S.V.Size()*Dt;
            V ArcStart=S.Age<=Dt?People[S.Owner].P+V(0,0,114):S.P-S.V*Dt;
            const bool Blocked=!Sight(ArcStart,S.P);
            if(Blocked){
                V Lo=ArcStart,Hi=S.P;
                for(int Step=0;Step<9;Step++){
                    const V Mid=(Lo+Hi)*.5;
                    if(Sight(ArcStart,Mid))Lo=Mid;else Hi=Mid;
                }
                LastWallImpact=Lo;
                WallFlash=.22f;
            }
            if (S.Distance>ThrowRange || Blocked)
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
                        (People[S.Owner].Job ? 51. : PillowHit))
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
        DrawText(Text, FLinearColor(0, 0, 0, .82f), X * W - TW * .5f + U, Y * H + U, Font, U * Scale);
        DrawText(Text, Pig(C), X * W - TW * .5f, Y * H, Font, U * Scale);
    };
    FLinearColor BG(.006f, .013f, .028f, .89f);
    if(GuideOpen){
        Bar(.12f,.105f,.76f,.79f,FLinearColor(.008f,.019f,.038f,.98f));
        Bar(.12f,.105f,.76f,.009f,Pig(Amber));
        Label(TEXT("遊び方    /    WARD 03"),.5f,.155f,1.45f,Amber);
        Label(TEXT("3対3で戦い、先に7点取れば勝ち。90秒で得点を比較。"),.5f,.26f,1.04f);
        Label(TEXT("相手をKOすると1点。復帰後の1.5秒間は無敵。"),.5f,.33f,.98f);
        Label(TEXT("患者は回転まくら、看護師はカート突進、医師は巨大ハンコ。"),.5f,.415f,.92f,Mint);
        Label(TEXT("密会が続けば患者に1点。看護師が入口でノックすると医療に1点。"),.5f,.49f,.9f);
        Label(TEXT("肩越し視点ではカメラの向きが前。矢印キーで視点を回転。"),.5f,.565f,.91f);
        Label(FString::Printf(TEXT("%s  長押し連射     %s  必殺技     %s  ノック     %s  視点"),
            *KeyName(4),*KeyName(6),*KeyName(8),*KeyName(9)),.5f,.69f,.98f,Amber);
        Label(TEXT("F1 または ESC で戻る"),.5f,.795f,.9f);
        return;
    }
#if !UE_BUILD_SHIPPING
    int Missing=0;
    for(int Style=0;Style<6;Style++)if(Rigs[Style]&&!Rigs[Style]->Individual)
        Label(FString::Printf(TEXT("個別リグ未使用   %s"),WardNames[Style]),.85f,.18f+.037f*Missing++,.82f,Amber);
#endif
    if (!Mode)
    {
        Bar(0, 0, 1, .157f, BG);
        Label(TEXT("F1   遊び方"),.91f,.057f,.9f,Mint);
        Label(TEXT("WARD   /   03     +     NIGHT SHIFT"), .5f, .011f, 1.91f);
        Label(TEXT("精神病棟大乱闘    /    3 対 3    KOで1点    7点先取    90秒"), .5f, .092f, 1.12f, Amber);
        Bar(0, .784f, 1, .216f, BG);
        float CX = Lineup ? .165f + Cursor * .223f : .271f + Cursor * .229f;
        Bar(CX - .071, .79f, .142f, .006f, Pig(Amber));
        if (Lineup)
        {
            const TCHAR *Names[] = {TEXT("[1] 悠  ゆう"), TEXT("[2] 誠  まこと"), TEXT("[3] 蓮  れん"),
                                    TEXT("[4] 美咲  みさき")};
            for (int n = 0; n < 4; n++)
                Label(Names[n], .165 + n * .223, .813f, 1.32f, n == Cursor ? Amber : Snow);
        }
        else
        {
            Label(Lineup ? TEXT("[ 1 ]    悠") : TEXT("[ 1 ]    患者"), .271f, .808f, 1.42f, Coral);
            Label(Lineup ? TEXT("[ 2 ]    誠") : TEXT("[ 2 ]    看護師"), .5f, .808f, 1.42f, Mint);
            Label(Lineup ? TEXT("[ 3 ]    蓮") : TEXT("[ 3 ]    医師"), .729f, .808f, 1.42f, Mint);
        }
        if (!Lineup)
        {
            Label(TEXT("回転まくら"), .271f, .873f, .83f, Amber);
            Label(TEXT("カート突進"), .5, .873f, .83f, Amber);
            Label(TEXT("巨大ハンコ"), .729f, .873f, .83f, Amber);
        }
        if(Lineup)
            Label(FString::Printf(TEXT("仲間   %s・%s"), WardNames[PatientTeams[Cursor][1]],
                  WardNames[PatientTeams[Cursor][2]]), .5, .873f, .83f, Amber);
        Label(Pad ? TEXT("十字キー  選択     A  決定     Y  患者一覧 / 戻る     RT  連射     X  ノック")
                  : TEXT("TAB  患者4人 / 戻る     ← →  選択     ENTER  決定     攻撃キー長押し  連射     P  設定"),
              .5, .935f, .82f);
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
            if(!I)Bar(P.X/W-.049f,P.Y/H-.037f,.098f,.041f,Pig(Amber));
            Bar(P.X / W - .046, P.Y / H - .033, .092f, .033f, BG);
            Label(FString::Printf(TEXT("%s%s %d"), !I ? TEXT("自") :
                                  F.Side == People[0].Side ? TEXT("＋") : TEXT("×"),
                                  WardNames[F.Portrait], int(F.HP)),
                  P.X / W, P.Y / H - .031, .63f, !I ? Amber : Snow);
            if (F.Safe > 0)
                Bar(P.X / W - .032, P.Y / H + .014, .064 * FMath::Min(F.Safe / 1.5f, 1.f), .004f, Pig(Amber));
        }
    }
    Bar(.3f, 0, .4f, .097f, BG);
    Label(FString::Printf(TEXT("患者   %d"), Points[0]), .38f, .022f, 1.18f, PatientColor);
    Label(Practice ? FString(TEXT("練習")) : FString::FromInt(FMath::CeilToInt(Left)), .5f, .015f,
          Left <= 10 ? 1.8f : 1.52f, Left <= 10 ? Amber : Snow);
    if ((Points[0] == 6 || Points[1] == 6) && Mode == 1 && !Practice)
        Label(Points[0]==Points[1]?TEXT("両チーム あと1点"):Points[0]==6?
            TEXT("患者 あと1点"):TEXT("医療 あと1点"), .779f, .028f, .85f, Amber);
    Label(FString::Printf(TEXT("%d   医療"), Points[1]), .62f, .022f, 1.18f, StaffColor);
    auto &User = People[0];
    if(Mode==1){
        if(GuideTime>0)
            Label(ShoulderView?TEXT("カメラ方向が前    F1 遊び方"):TEXT("F1   遊び方"),.136f,.036f,.85f,Amber);
        int UpperCount=0,LowerCount=0;
        for(int K=1;K<3;++K){
            const auto& Ally=People[K];
            if(Ally.Wait>0||Private(K))continue;
            auto Point=Project(Ally.P+V(0,0,165));
            if(Point.Z>0&&Point.X>0&&Point.X<W&&Point.Y>0&&Point.Y<H)continue;
            const V Direction=R(0,ShoulderView?-LookYaw:0,0).RotateVector(Ally.P-User.P);
            const bool Right=Direction.Y>=0;
            const float X=Right?.948f:.052f;
            const float Y=.37f+.095f*(Right?UpperCount++:LowerCount++);
            const int Color=Ally.Side?StaffColor:PatientColor;
            Bar(X-.049f,Y-.005f,.098f,.046f,BG);
            const TCHAR* Arrow=FMath::Abs(Direction.X)>FMath::Abs(Direction.Y)?
                (Direction.X>0?TEXT("↑"):TEXT("↓")):(Right?TEXT("→"):TEXT("←"));
            Label(FString::Printf(TEXT("%s %s"),Arrow,WardNames[Ally.Portrait]),X,Y,.75f,Color);
        }
    }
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
        if(WallFlash>0){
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
            if(Fighter.Wait<=0 && Fighter.Safe>0 && Fighter.Safe<=.6f)
                Circle(Fighter.P,50.+Fighter.Safe*32.,Amber);
        if(CallState==2 && Responder==0 && User.Wait<=0){
            const V Center=Door(CallBay)+V(0,0,6);
            for(int Sign:{-1,1}){
                auto Edge=[&](int X){return Center+V(X,Sign*FMath::Sqrt(KnockRadius*KnockRadius-X*X),0);};
                for(int X=-int(KnockHalfWidth);X<KnockHalfWidth;X+=9)Line3(Edge(X),Edge(X+9),ReadyToKnock()?Mint:Amber,3);
                Line3(Edge(int(KnockHalfWidth)*Sign),Center+V(KnockHalfWidth*Sign,0,0),Amber,2);
                Line3(Edge(-int(KnockHalfWidth)*Sign),Center-V(KnockHalfWidth*Sign,0,0),Amber,2);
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
                    Label(Effect.Connected ? TEXT("承認済") : TEXT("要再提出"), P.X / W, P.Y / H - .02, 1.03f, 0xff6650);
                }
            }
        }

    }
    Bar(.02f, .896f, .37f, .077f, BG);
    Label(FString::Printf(TEXT("%s    HP %d    %s  %s"), WardNames[User.Portrait], int(User.HP),
                          Pad ? TEXT("A") : *KeyName(6),
                          User.Power > 0 ? *FString::Printf(TEXT("%.1f"), User.Power) : TEXT("READY")),
          .205f, .91f, 1.08f, Amber);
    if (!CaptureOff && FParse::Param(FCommandLine::Get(), TEXT("WardCaptureActive")))
        Label(TEXT("顔入力   F8 停止"), .93f, .032f, .7f, Amber);
    if (HitClock > 0 && Mode == 1)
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
    TArray<FVector2D,TInlineAllocator<6>> DoorLabels;
    for (int k = 0; k < 6; k++)
    {
        auto Pin = Project(Door(k) + V(0, 0, ShoulderView ? 250 : 102));
        bool Alert = CallState && k == CallBay;
        const V BodyPin=Project(User.P+V(0,0,120));
        if(BodyPin.Z>0&&FMath::Abs(Pin.X-BodyPin.X)<.10*W&&FMath::Abs(Pin.Y-BodyPin.Y)<.17*H){
            const double X=BodyPin.X+(BodyPin.X<.5*W?.124:-.124)*W;
            if(Pin.Z>0 && X>.063*W&&X<.937*W && Pin.Y>H*.189 && Pin.Y<H*.83)
                DrawLine(Pin.X,Pin.Y+.023*H,X,Pin.Y+.023*H,Pig(Alert?Amber:Snow),U);
            Pin.X=X;
        }
        if (Pin.Z > 0 && Pin.X > .063 * W && Pin.X < .937 * W && Pin.Y > H * .189 && Pin.Y < H * .83)
        {
            DoorLabels.Emplace(Pin.X,Pin.Y+H*.023);
            if(Alert) Bar(Pin.X/W-.044f,Pin.Y/H-.006f,.088f,.058f,Pig(Amber));
            Bar(Pin.X / W - .039f, Pin.Y / H, .078f, .046f, BG);
            Label(FString::Printf(TEXT("%d号室"), 301 + k), Pin.X / W, Pin.Y / H + .006f, .79f, Alert ? Coral : Snow);
        }
    }
    if (CallState && Mode == 1)
    {
        Bar(.20f, .107f, .60f, .067f, BG);
        FString Hint = CallState == 1 ? TEXT("消灯後の密会！？  ２人が病室へ移動中")
                       : Responder == 0
                           ? (ReadyToKnock() ? (Pad ? TEXT("X  ノック！") : KeyName(8) + TEXT("  ノック！"))
                                             : TEXT("入口でノックすると医療 ＋1"))
                           : TEXT("密会中！  看護師が止めに向かう！");
        Label(FString::Printf(TEXT("%d号室    %s    %d秒"), 301 + CallBay, *Hint, FMath::CeilToInt(CallTime)), .5, .121f,
              .94f, Amber);
        V Delta = Door(CallBay) - User.P;
        V Rel = R(0, ShoulderView ? -LookYaw : 0, 0).RotateVector(Delta);
        FVector2D Tip = FVector2D(Rel.Y, -Rel.X).GetSafeNormal();
        FVector2D BasePt(W * .5, H * .5), Arrow = BasePt + Tip * H * .19;
        for(double Radius:{.19,.245,.135,.285,.09}){
            const FVector2D Candidate=BasePt+Tip*H*Radius;
            if(!DoorLabels.ContainsByPredicate([&](FVector2D Pin){
                return FMath::Abs(Pin.X-Candidate.X)<W*.045+U*26&&FMath::Abs(Pin.Y-Candidate.Y)<H*.032+U*26;
            })){Arrow=Candidate;break;}
        }
        for (int K : {-1, 1})
            DrawLine(Arrow.X, Arrow.Y, Arrow.X - U * (Tip.X * 20 + K * Tip.Y * 10),
                     Arrow.Y - U * (Tip.Y * 20 - K * Tip.X * 10), Pig(Amber), U * 5);
    }
    else if (NoticeTime > 0 && (Mode == 1 || Mode==2))
    {
        Bar(.23f, .109f, .54f, .067f, BG);
        Bar(.23f, .109f, .006f, .067f, Pig(NoticeSide==1?StaffColor:PatientColor));
        Label(Notice, .5, .12f, 1.04f, NoticeSide==1?StaffColor:PatientColor);
    }
    if (Mode == 1 && Flash > 0 && !CallState)
        Label(Callout, .5, .22f, 1.12f, Amber);
    if (Mode == 1)
    {
        int Here = Bay(User.P);
        Label(Here < 0 ? FString(TEXT("中央ホール")) : FString::Printf(TEXT("%d号室"), 301 + Here), .87f, .92f, .9f,
              Amber);
    }
    if (User.Wait > 0){
        Label(FString::Printf(TEXT("復帰まで %.1f秒"), User.Wait), .5f, .43f, 1.5f);
        Label(FString::Printf(TEXT("復帰時の必殺技待ち %.1f秒"),FMath::Max(0.f,User.Power-User.Wait)),.5f,.49f,.83f,Amber);
    }
    else if (User.Safe > 0 && Mode == 1)
        Label(FString::Printf(TEXT("無敵 %.1f秒"), User.Safe), .5, .82f, .96f, Amber);
    if (Mode == 3 && EditKeys)
    {
        Bar(.23f, .07f, .54f, .86f, BG);
        Label(TEXT("操作設定   /   キー割り当て"), .5, .105f, 1.2f, Amber);
        for (int i = 0; i < 10; i++)
        {
            float Y = .202f + i * .052f;
            if (ActionIndex == i)
                Bar(.29f, Y - .005, .42f, .048f, Pig(0x215863));
            Label(Actions[i], .4f, Y, .93f);
            Label(KeyName(i), .612f, Y, .92f, i == ActionIndex ? Amber : Snow);
        }
        Label(KeyMessage, .5, .744f, .85f, Amber);
        Label(TEXT("↑ ↓  選択    ENTER  変更    DELETE  初期化"), .5, .812f, .82f);
        Label(TEXT("TAB   設定に戻る"), .5, .864f, .79f);
    }
    else if (Mode == 3)
    {
        Bar(.22f, .018f, .56f, .963f, BG);
        Label(TEXT("一時停止    /    設定"), .5, .045f, 1.26f, Amber);
        for (int i = 0; i < NumOptions; i++)
        {
            float Y = .122f + i * .046f;
            if (MenuIndex == i)
                Bar(.27f, Y - .005, .46f, .045f, Pig(0x215863));
            Label(OptionNames[i], .408f, Y, .82f);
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
            }
            Label(Value, .637f, Y, .82f, MenuIndex == i ? Amber : Snow);
        }
        Label(Pad ? TEXT("十字キー  設定    START  再開    B  役変更")
                  : TEXT("↑ ↓  項目     ← →  変更     P  再開     B  役変更     ESC  終了"),
              .5, .844f, .8f, Amber);
        Label(Pad ? TEXT("左  移動    RT  攻撃    A  必殺技    X  ノック    Y  視点")
                  : FString::Printf(TEXT("%s  攻撃   %s  必殺技   %s  ノック   %s  視点   TAB  キー変更"), *KeyName(4),
                                    *KeyName(6), *KeyName(8), *KeyName(9)),
              .5, .909f, .76f);
    }
    else if (Mode == 2)
    {
        Bar(.22f, .213f, .56f, .563f, BG);
        Label(FString::Printf(TEXT("対戦コード %04d     最長連続得点   患者 %d   医療 %d"), MatchCode, BestRun[0],
                              BestRun[1]),
              .5, .233f, .73f);
        Label(Points[User.Side] < Points[1 - User.Side] ? TEXT("ヒント  壁の角を使い、突進を横へ避けよう")
              : User.Knocks                             ? TEXT("今夜の名場面  ノックで一件落着！")
              : User.HP == 100 && !User.Wait            ? TEXT("余裕のフィニッシュ！")
                                                        : TEXT("消灯時間、延長決定！"),
              .5, .707f, .81f, Amber);
        Label(WardOutcome(Points[User.Side],Points[1-User.Side]),
              .5, .282f, 1.75, Amber);
        Label(FString::Printf(TEXT("自分の記録     KO  %d     ノック成功  %d"), User.KOs, User.Knocks), .5, .385f, 1.01f);
        for (int i = 0; i < 6; i++)
            Label(FString::Printf(TEXT("%s  %d KO"), WardNames[People[i].Portrait], People[i].KOs), i < 3 ? .38 : .62,
                  .459 + .045 * (i % 3), .8f, People[i].Side ? StaffColor : PatientColor);
        Label(Pad ? TEXT("A  再戦      B  役を変更") : TEXT("ENTER 再戦    R 同じ乱数    B 役変更    ESC 終了"), .5,
              .647f, .97f, Amber);
    }
}
#include "QA.inl"
#include "Series.inl"
void AWardHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Room)
        Build();
    float Dt = FMath::Min(.05f, GetWorld()->GetDeltaSeconds()), Old = Time;
    if (FParse::Param(FCommandLine::Get(), TEXT("WardSeries")))
    {
        SeriesStep();
        return;
    }
#if WITH_EDITOR
#include "WardTour.inl"
    if(FParse::Param(FCommandLine::Get(),TEXT("WardGait"))){
        static int Sample=0;
        static FString Record=TEXT("Rate,Frame,Seconds,PositionCm,SpeedCmSec,Phase,WalkWeight,RunWeight,LegGapCm,Foot0Z,Foot1Z\n");
        Test=true;
        const int Rate=FParse::Param(FCommandLine::Get(),TEXT("WardSixty"))?60:30;
        const float Delta=1.f/Rate;
        const double T=double(Sample)/Rate;
        if(Sample==0){
            Lead=3;
            BeginRound(0);
            Dividers->SetActorHiddenInGame(true);
            Ceiling->SetActorHiddenInGame(true);
            for(int K=1;K<6;K++)People[K].Body->SetActorHiddenInGame(true);
            People[0].P=V(0,-142,0);
        }
        if(Sample>=6*Rate){
            FFileHelper::SaveStringToFile(Record,*(FPaths::ProjectSavedDir()/TEXT("Gait.csv")));
            PlayerOwner->ConsoleCommand(TEXT("quit"));return;
        }
        auto& F=People[0];
        // Integrate the same path exactly across frame rates, including
        // fractional frames at velocity changes.
        auto Location=[](double Seconds){
            const auto Span=[&](double Start,double End){return FMath::Clamp(Seconds-Start,0.,End-Start);};
            const double Ramp=Span(.8,2.);
            return -142.+155.*Ramp+67.5*Ramp*Ramp-185.*Span(2.,3.4)
                   +170.*Span(3.4,4.25)-170.*Span(4.25,5.1);
        };
        const double Speed=(Location(T)-F.P.Y)/Delta;
        V Aim=T<3.4?V::RightVector:-V::ForwardVector;
        V Travel(0,Speed*Delta,0);
        Time+=Delta;
        F.P+=Travel;
        ApplyMotion(F,0,FMath::Abs(Speed),Delta,Aim,Travel);
        F.LastFace=-1;AnimateFace(0);
        const auto Foot=[&](int K){
            return F.Ankles[K]->GetComponentLocation();
        };
        V A=Foot(0),B=Foot(1);
        const auto Inverse=F.Body->GetActorTransform().Inverse();
        const double Gap=Inverse.TransformPosition(A).Y-Inverse.TransformPosition(B).Y;
        Record+=FString::Printf(TEXT("%d,%d,%.4f,%.4f,%.2f,%.7f,%.6f,%.6f,%.5f,%.4f,%.4f\n"),Rate,
            Sample,T,F.P.Y,Speed,F.Walk,F.Blend,F.RunWeight,Gap,SoleZ(F,0),SoleZ(F,1));
        Cam->GetCameraComponent()->SetFieldOfView(55);
        Cam->SetActorLocationAndRotation(V(-465,0,184),R(-12,0,0));
        for(int Y=-200;Y<=200;Y+=25){
            V Begin=Project(V(-42,Y,1)),End=Project(V(Y%100==0?46:12,Y,1));
            if(Begin.Z>0&&End.Z>0)DrawLine(Begin.X,Begin.Y,End.X,End.Y,FLinearColor(.3f,1.f,.85f,.64f),2);
        }
        DrawText(FString::Printf(TEXT("%d FPS    %.2f s    25 cm"),Rate,T),FLinearColor::White,28,24,GEngine->GetLargeFont(),1.14f);
        if(Sample>=3)
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Step%d.png"),Sample),true,false);
        Sample++;
        return;
    }
    // Use the real wardrobe, lighting, rig and pose update. Inject only the
    // facial input and camera for repeatable comparisons in the editor.
    if(FParse::Param(FCommandLine::Get(),TEXT("WardStudy"))){
        static int Frame=0;
        static FString Timing=TEXT("Frame,Style,View,Smile,Brow,Jaw,Lid,PoseAndMeshMs\n");
        Test=true;
        if(Frame==0){
            Lead=3;
            BeginRound(1);
            Dividers->SetActorHiddenInGame(true);
            Ceiling->SetActorHiddenInGame(true);
        }
        if(Frame>0 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())return;
        const int Shot=Frame/30;
        const bool Clinic=Shot>=18;
        const bool Sequence=Shot>=36;
        const int PersonId=Sequence?(Frame-1080)/40:Shot/3%6;
        if(PersonId>=6){
            StudyFrame=FStudyFrame{};
            FFileHelper::SaveStringToFile(Timing,*(FPaths::ProjectSavedDir()/TEXT("ExpressionTiming.csv")));
            PlayerOwner->ConsoleCommand(TEXT("quit"));
            return;
        }
        StudyFrame=FStudyFrame{};
        StudyFrame.Enabled=true;
        if(!Sequence){
            StudyFrame.Smile=Shot%3==1?.76:0.;
            StudyFrame.Brow=Shot%3==2?.85:0.;
            StudyFrame.Jaw=Shot%3==2?.68:.025;
            StudyFrame.Lid=Shot%3==1?.24:Shot%3==2?0.:.17;
        }else{
            double Clock=(Frame-1080)%40;
            StudyFrame.Lid=.17+.83*FMath::Max(0.,1.-FMath::Abs(Clock-12.)/5.);
            StudyFrame.Jaw=.025+.69*FMath::Max(0.,1.-FMath::Abs(Clock-27.)/10.);
            StudyFrame.Smile=.55*FMath::Max(0.,1.-FMath::Abs(Clock-21.)/14.);
        }
        Time+=1.f/30;
        Dividers->SetActorHiddenInGame(!Clinic||Sequence);
        for(int I=0;I<6;++I){
            auto& Actor=People[I];
            const bool Active=Actor.Portrait==PersonId;
            Actor.Body->SetActorHiddenInGame(!Active);
            if(!Active)continue;
            Actor.Body->SetActorLocationAndRotation(Clinic&&!Sequence?V(35,946,0):V(460,0,0),
                                                    R(0,Sequence?166.:180.,0));
            R Pose=R::ZeroRotator;
            Actor.LastFace=-1;
            const double Start=FPlatformTime::Seconds();
            AnimateFace(I,&Pose);
            const double Elapsed=1000.*(FPlatformTime::Seconds()-Start);
            Timing+=FString::Printf(TEXT("%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%.5f\n"),
                Frame,PersonId,Sequence?2:Clinic?1:0,Actor.Grin,Actor.Brow,StudyFrame.Jaw,Actor.Lid,Elapsed);
            V Center=Actor.Head->GetComponentLocation()+V(-3,0,11.5);
            Cam->GetCameraComponent()->SetFieldOfView(18);
            Cam->SetActorLocationAndRotation(Center-V(184,0,0),R::ZeroRotator);
        }
        if(Sequence)
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Blink%d.png"),Frame-1080),true,false);
        else if(Frame%30==26)
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Study%d.png"),Shot),true,false);
        if(Frame==550){
            FString Measures=TEXT("Sample,Style,SolveMs\n");
            for(int Repeat=0;Repeat<64;Repeat++)for(int I=0;I<6;I++){
                auto& Actor=People[I];
                auto& Rig=Rigs[Actor.Portrait];
                TArray<V> Positions=Actor.Neutral;
                const double Start=FPlatformTime::Seconds();
                const bool Solved=Rig&&Rig->Solve(Actor,Positions,.2f,.5f,.35f,.36f,0,false);
                const double Ms=1000.*(FPlatformTime::Seconds()-Start);
                if(Solved)Measures+=FString::Printf(TEXT("%d,%d,%.6f\n"),Repeat,Actor.Portrait,Ms);
            }
            FFileHelper::SaveStringToFile(Measures,*(FPaths::ProjectSavedDir()/TEXT("RigTiming.csv")));
        }
        Frame++;
        return;
    }
#endif
    if(FParse::Param(FCommandLine::Get(),TEXT("WardPortrait"))){
        static int Frame=0;
        Test=true;
#if WITH_EDITOR
        if(Frame==1 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())return;
#endif
        int Stage=Frame/40;
        if(Stage>=12){PlayerOwner->ConsoleCommand(TEXT("quit"));return;}
        if(Frame==0){
            Lead=3;
            BeginRound(1);
            Dividers->SetActorHiddenInGame(true);
            Ceiling->SetActorHiddenInGame(true);
        }
        Time+=1.f/30;
        for(int I=0;I<6;I++){
            auto& Person=People[I];
            bool Active=Person.Portrait==Stage%6;
            Person.Body->SetActorHiddenInGame(!Active);
            if(!Active)continue;
            Person.Body->SetActorLocationAndRotation(V(460,0,0),R(0,Stage<6?180:148,0));
            const R Still=R::ZeroRotator;
            AnimateFace(I,&Still);
            V Center=Person.Head->GetComponentLocation()+V(-3,0,11.5);
            Cam->GetCameraComponent()->SetFieldOfView(18);
            Cam->SetActorLocationAndRotation(Center-V(184,0,0),R::ZeroRotator);
        }
        if(Frame%40==36)FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Portrait%d.png"),Stage),true,false);
        Frame++;
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("WardHands"))){
        static int Frame=0;
        Test=true;
        if(Frame==0){
            Lead=3;BeginRound(0);
            Dividers->SetActorHiddenInGame(true);
            Ceiling->SetActorHiddenInGame(true);
        }
        const int Slot=Frame/65,Tick=Frame%65;
        if(Slot>=6){PlayerOwner->ConsoleCommand(TEXT("quit"));return;}
        Time+=1.f/30;
        for(int I=0;I<6;I++)People[I].Body->SetActorHiddenInGame(I!=Slot);
        auto& Person=People[Slot];
        Person.P=V(430,0,0);
        Person.Fire=FMath::Max(0.,.68-(Tick-19.)/30.);
        Person.Charging=Tick>=16&&Tick<26;
        if(Tick<19)Person.Fire=0;
        ApplyMotion(Person,0,0,1.f/30,V(-1,0,0),V::ZeroVector);
        Person.LastFace=-1;AnimateFace(Slot);
        Cam->GetCameraComponent()->SetFieldOfView(40);
        Cam->SetActorLocationAndRotation(V(116,-82,103),R(0,14,0));
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Hand%d.png"),Frame),true,false);
        ++Frame;
        return;
    }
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
        if(Stage>9){PlayerOwner->ConsoleCommand(TEXT("quit"));return;}
        Time+=1.f/30;
        if(Stage>=7){
            if(Frame==224){
                BeginRound(0);
                NextCall=-1;
                for(auto& P:People){P.Power=6;P.Fire=10;}
                for(int K=0;K<3;K++)Damage(3,K,120,V(0,-1,0));
                Cam->GetCameraComponent()->SetFieldOfView(89);
            }
            if(Frame==272){
                for(int K=3;K<6;K++)People[K].P=SpawnLane(0,false)+V(95*(K-4),40,0);
            }
            Play(.05f);
            Cam->SetActorLocationAndRotation(V(-494,-410,944),R(-62,0,0));
            Show();
            if(Frame%32==10)FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Inspection%d.png"),Stage),true,false);
            else if(FParse::Param(FCommandLine::Get(),TEXT("WardRecord")))
                FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Recovery%d.png"),Frame-224),true,false);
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
    const bool Benchmark = FParse::Param(FCommandLine::Get(), TEXT("WardBench"));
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
            PlayerOwner->ConsoleCommand(TEXT("quit"));
        }
    }
    if ((Mode != 3 || Test)&&!GuideOpen)Time += Dt;
    if(Mode==1&&!GuideOpen)GuideTime=FMath::Max(0.f,GuideTime-Dt);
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
    if(Press(EKeys::F1)&&!Choosing&&(Mode==0||Mode==1||GuideOpen))GuideOpen=!GuideOpen;
    if(GuideOpen&&Press(EKeys::Escape)){GuideOpen=false;Show();return;}
    if(GuideOpen){Show();return;}
    bool ExitKey = Press(EKeys::Escape);
    if (ExitKey && Mode != 1)
        PlayerOwner->ConsoleCommand(TEXT("quit"));
    if (!Mode)
    {
        for (int I = 0; I < (Lineup ? 4 : 3); I++)
        {
            People[I].Body->SetActorLocationAndRotation(
                DisplaySpot(I,Cursor,Lineup,People[I].Head->GetRelativeLocation().Z,Time),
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
            AdvanceMatch(Test ? Dt : GetWorld()->GetDeltaSeconds());
        }
        Shake = FMath::Max(0.f, Shake - Dt);
        auto P = People[0].P;
        if ((Press(Bound[9]) || Press(EKeys::Gamepad_FaceButton_Top)) && Mode == 1)
            {ShoulderView = !ShoulderView;GuideTime=3.f;}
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
                LookYaw = TrackFacing(LookYaw,People[0].Body->GetActorRotation().Yaw,TurnRate,Dt,People[0].Dash>0 || People[0].Windup>0);
            R AimCamera(0, LookYaw, 0);
            V Eye = BehindPlayer(P,AimCamera,ShoulderSide,Dt,ArmLength,CallState==2?CallBay:-1);
            Cam->GetCameraComponent()->SetFieldOfView(ViewFov);
            Cam->SetActorLocationAndRotation(Eye, (P + AimCamera.RotateVector(V(485, 0, 106)) - Eye).Rotation() +
                                                      R(People[0].Wait>0?0.f:CamPitch, 0, 0));
        }
        else
        {
            Cam->GetCameraComponent()->SetFieldOfView(78 * Zoom);
            Cam->SetActorLocationAndRotation(
                OverheadEye(P,Shake,ShakeLevel,Time), R(-39, 0, 0));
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
        UpdateVisibility(Cam->GetActorLocation());
    }
    Dividers->SetActorHiddenInGame(!Mode);
    Dividers->SetActorScale3D(V(1, 1, ShoulderView ? 1 : .23));
    for (int J = 0; J < (Mode ? 6 : Lineup ? 4 : 3); J++)
        AnimateFace(J);
    Ceiling->SetActorHiddenInGame(!Mode || !ShoulderView);
    Show();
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
        if (CallState == 2 && Mode == 1 && !HasCallShot)
        {
            HasCallShot = true;
            FScreenshotRequest::RequestScreenshot(TEXT("Curtain.png"), true, false);
        }
        if (Time > 44)
            PlayerOwner->ConsoleCommand(TEXT("quit"));
    }
}
