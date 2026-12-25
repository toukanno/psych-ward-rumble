#include "WardMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UnrealClient.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

static void PopSound(UObject *Context, float Hz, float End, float Duration)
{
    USoundWaveProcedural *Sound = NewObject<USoundWaveProcedural>();
    Sound->SetSampleRate(24000);
    Sound->NumChannels = 1;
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
    void Finish(AActor *Owner, USceneComponent *Parent, int Job)
    {
        auto Mesh = NewObject<UProceduralMeshComponent>(Owner);
        Mesh->SetupAttachment(Parent);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->CreateMeshSection_LinearColor(0, Vertices, Indices, Normals, UV, Tint, TArray<FProcMeshTangent>(), false,
                                            false);
        Mesh->SetMaterial(
            0, LoadObject<UMaterialInterface>(
                   nullptr, *(Tint.Num() ? FString::Printf(TEXT("/Game/Real/M_Neck%d.M_Neck%d"), Job, Job)
                                         : FString::Printf(TEXT("/Game/Real/M_Scan%d.M_Scan%d"), Job, Job))));
        Mesh->RegisterComponent();
    }
};
void AnatomySection(AActor *Owner, USceneComponent *Parent, int Job, int Portrait, int Section, int Lo, int Hi, V Pivot,
                    double Scale)
{
    const double Center = Job == 2 ? 326 : Job == 1 ? 343 : 340;
    const int Cols = Section == 0 ? 25 : 18;
    for (int Back = 0; Back <= 1; Back++)
    {
        FWardSurface Surface;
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
                else
                    Depth = FMath::Min(87., Width * .76);
            }
            else if (Section >= 3)
            {
                Depth = Width * 1.12;
                if (Y > 1150)
                {
                    double Shoe = FMath::Clamp((Y - 1150) / 60., 0., 1.);
                    Depth += Shoe * 56;
                    Shift = Shoe * 44;
                }
            }
            else if (Y > 609)
                Depth = FMath::Min(32., Width * 1.48);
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

                V Position = V(X, Middle + Width * S, 1231 - Y) * Scale;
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
                Surface.UV.Add({((H + L) * .5 + (Back ? S : -S) * ((H - L) * .5 - Edge)) / 1254., (Y + .5) / 1254.});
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
        Surface.Finish(Owner, Parent, Job);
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
    Test = FParse::Param(FCommandLine::Get(), TEXT("WardTest"));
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
        bool Back =
            Source.Positions[Triangle.X].Y + Source.Positions[Triangle.Y].Y + Source.Positions[Triangle.Z].Y < 6.;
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
                F.Complexion.Add(FLinearColor::White);
                int J = F.EyeIndices.Add(Index);
                EyeTris.Add(J);
                EyeSeen.Add(N, J);
                F.EyeNormals.Add(Norm);
                F.EyeCenters.Add(P - Norm * (1.39 * Scale / .145));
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
                P = V(30 * FMath::Cos(A) - 6, (ID == 3 ? 32. : 28.) * FMath::Sin(A), -5) * .145;
            }
            double C = FMath::Cos(A), S = FMath::Sin(A);
            // Keep both sides of each triangle inside the same photograph.
            double L = Collar[Back ? 5 : 3], H = Collar[Back ? 6 : 4];
            double Mix = Locked ? 1. : 1. - FMath::SmoothStep(147.7, 151.4, Z);
            Mix *= Locked ? 1. : 1. - FMath::SmoothStep(5.8, 9.8, Q.Y);
            double Shade = 1. - FMath::SmoothStep(190., 232., 200.);
            double Gain =
                (1. - .31 * Shade) * (1. - (ID == 3   ? .37
                                            : ID == 4 ? .2
                                                      : .10) *
                                               FMath::Max(Shade, 1. - FMath::SmoothStep(.35, .91, FMath::Abs(S))));
            double SampleWidth = (H - L) * .5 - 6.;
            F.CollarUV.Add(
                {((H + L) * .5 + (Back ? S : -S) * SampleWidth * FMath::Lerp(.5, 1., double(Locked))) / 1254.,
                 200.5 / 1254.});
            if (!Locked)
            {
                double Taper = (1. - FMath::SmoothStep(147., 151.3, Z)) * (1. - FMath::SmoothStep(5.2, 8., Q.Y));
                P.Y = FMath::Lerp(P.Y, (ID == 3 ? 4.5 : 3.96) * S, Taper);
                P.X = FMath::Lerp(P.X, 4.1 * C - .96, Taper);
            }
            F.Pores.Add({.5 + Side * .055, (Z - 145.) * .043});
            F.Complexion.Add(FLinearColor(Gain, Gain * .95, Gain * .96, Mix));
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
                {U / ((ID > 2 || ID == 1) ? 1774. : 1254.), (Row[0] + .5) / ((ID > 2 || ID == 1) ? 887. : 1254.)});
            double Eye = FMath::Exp(-FMath::Square((FMath::Abs(Side) - 3.15) / 1.94)) * Face;
            double Brow = Eye * FMath::Exp(-FMath::Square((Z - 162.6) / 1.16));
            double Lip =
                Face * FMath::Exp(-FMath::Square((Z - 153.5) / 1.15) - FMath::Square((FMath::Abs(Side) - 2.1) / 1.6));
            F.Muscles.Add(FVector4f(Eye, Brow, Lip, Z));
        }
    }
    F.Skin->CreateMeshSection_LinearColor(0, F.Neutral, Indices, F.Normal, F.FaceUV, F.CollarUV, F.Pores, {},
                                          F.Complexion, TArray<FProcMeshTangent>(), false);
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
    F.Skin->RegisterComponent();
    if (auto Asset = LoadObject<UGroomAsset>(nullptr, *FString::Printf(TEXT("/Game/Real/Hair%d.Hair%d"), ID, ID)))
    {
        auto Hair = NewObject<UGroomComponent>(F.Body);
        Hair->SetupAttachment(F.Head);
        Hair->SetRelativeScale3D(V(Scale / .145));
        Hair->SetGroomAsset(Asset);
        Hair->RegisterComponent();
    }
    return true;
}
void ApplyMotion(FContender &F, int I, double Speed, float Dt, V Aim)
{
    bool Run = Speed > 300;
    const auto Cycle = Run ? RunCycle : WalkCycle;
    int Count = Run ? UE_ARRAY_COUNT(RunCycle) : UE_ARRAY_COUNT(WalkCycle);
    F.Blend = FMath::FInterpTo(F.Blend, Speed > 15 ? 1.f : 0.f, Dt, 11);
    F.Walk = FMath::Fmod(F.Walk + Dt * 60 * FMath::Clamp(float(Speed / (Run ? 455. : 165.)), .6f, 1.45f), float(Count));
    int N = int(F.Walk);
    auto Channel = [&](int K) { return FMath::Lerp(Cycle[N][K], Cycle[(N + 1) % Count][K], F.Walk - N) * F.Blend; };
    double Drop = 0;
    for (int K = 0; K < 2; K++)
    {
        int J = 4 * (1 - K);
        double Thigh = Channel(J), Shin = Channel(J + 1) * .89;
        F.Legs[K]->SetRelativeRotation(R(Thigh, 0, (K ? -1 : 1) * 5. * F.Blend));
        F.Knees[K]->SetRelativeRotation(R(Shin, 0, 0));
        double Length =
            36 * FMath::Cos(FMath::DegreesToRadians(Thigh)) + 46 * FMath::Cos(FMath::DegreesToRadians(Thigh + Shin));
        Drop = FMath::Max(Drop, Length);
        FQuat Upper = R(Channel(J + 2), 0, K ? -7 : 7).Quaternion();
        FQuat Lower = R(9 * (1 - F.Blend) + Channel(J + 3), 0, 0).Quaternion();
        if (F.Dash > 0)
        {
            Upper = R(28, 0, K ? -7 : 7).Quaternion();
            Lower = R(48, 0, 0).Quaternion();
        }
        else if (!K && F.Fire > 0)
        {
            // Fit the captured arm directions in component space, then undo the parent rotation.
            double T = FMath::Clamp(((I ? .93 : .36) - F.Fire) / (I ? .62 : .35), 0., 1.);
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
    double Z = FMath::Max(-9., Drop - 82) + Channel(8) * .31;
    F.Body->SetActorLocationAndRotation(F.P + V(0, 0, Z),
                                        R(0, Aim.Rotation().Yaw + Channel(10) * .6, Channel(9) * .16));
}
} // namespace
void AWardHUD::AnimateFace(int I)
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
    double Exert = FMath::Clamp((F.Fire - (I ? .68 : .08)) * 4., 0., 1.);
    double Squint = FMath::Max(Blink, Hurt);
    double Jaw = .08 + Exhale * .14 + Exert * .42 + Hurt * .72;
    double Smile = Mode == 2 ? (Points[F.Side] > Points[1 - F.Side] ? 1. : -.6) : .32 * FMath::Sin(Phase * 1.7) - Hurt;
    F.Head->SetRelativeRotation(R(1.1 * FMath::Sin(Phase * 2) + Hurt * 9, 4 * FMath::Sin(Phase * 1.05),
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
    bool Solved = Rig->Solve(F, Pose, Squint, BrowLift - .54 * Exert, Smile * .59, Jaw * .47, Hurt, I == 0);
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
        double Mix = F.Complexion[N].A;
        if (Mix <= 0)
            continue;
        Pose[N] = FMath::Lerp(Pose[N], Undo.RotateVector(F.Neutral[N]), Mix);
        Normals[N] = FMath::Lerp(Normals[N], Undo.RotateVector(F.Normal[N]), Mix).GetSafeNormal();
    }
    F.Skin->UpdateMeshSection_LinearColor(0, Pose, Normals, UV, F.CollarUV, F.Pores, {}, F.Complexion, {}, false);
    TArray<V> Globes, Glints;
    auto Look = R(.85 * FMath::Sin(Phase * 1.6), 2.1 * FMath::Sin(Phase * 1.26) - 1.8 * FMath::Sin(Phase * 1.05), 0)
                    .Quaternion();
    for (int K = 0; K < F.EyeIndices.Num(); K++)
    {
        int N = F.EyeIndices[K];
        Globes.Add(F.EyeCenters[K] + Look.RotateVector(Pose[N] - F.EyeCenters[K]));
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
    int Cast[4] = {0, 3, 4, 5};
    int Teams[4][3] = {{0, 5, 3}, {3, 5, 4}, {4, 5, 0}, {5, 0, 4}};
    F.Portrait = Job ? Job : Mode ? Teams[Lead][I % 3] : Cast[I];
    if (F.Portrait == 5)
        Scale = 164. / 1213.;
    if (F.Portrait == 3)
        Scale *= .975;
    if (F.Portrait == 4)
        Scale *= 1.018;
    F.Walk = I * 7.05f;
    F.Head = Joint(A, BodyRoot, V(0, 0, 1036 * Scale));
    bool Ready = FitFace(F, Scale);
    AnatomySection(A, BodyRoot, Job, F.Portrait, 0, Ready ? 200 : 0, 800, V::ZeroVector, Scale);
    for (int K = 0; K < 2; K++)
    {
        double SignSide = K ? -1. : 1.;
        V Shoulder = V(0, SignSide * 123, 1231 - 276) * Scale;
        V Elbow = V(0, SignSide * 172, 1231 - 443) * Scale;
        V Hip = V(0, SignSide * 62, 1231 - 654) * Scale;
        V Knee = V(0, SignSide * 77, 1231 - 905) * Scale;
        F.Arms[K] = Joint(A, BodyRoot, Shoulder);
        F.Elbows[K] = Joint(A, F.Arms[K], Elbow - Shoulder);
        F.Legs[K] = Joint(A, BodyRoot, Hip);
        F.Knees[K] = Joint(A, F.Legs[K], Knee - Hip);
        AnatomySection(A, F.Arms[K], Job, F.Portrait, 1 + K, 230, 455, Shoulder, Scale);
        AnatomySection(A, F.Elbows[K], Job, F.Portrait, 1 + K, 431, 750, Elbow, Scale);
        AnatomySection(A, F.Legs[K], Job, F.Portrait, 3 + K, 570, 920, Hip, Scale);
        AnatomySection(A, F.Knees[K], Job, F.Portrait, 3 + K, 890, 1240, Knee, Scale);
    }
}

#include "Bays.inl"
void AWardHUD::BeginRound(int K)
{
    PopSound(this, 250, 1050, .29f);
    EndCall(-1);
    NextCall = Test ? 89.f : FMath::FRandRange(83.f, 87.f);
    NoticeTime = 0;
    Choice = K;
    LookYaw = K ? -90 : 90;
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
        F.P = {I % 3 == 0 ? 0. : I % 3 == 1 ? -422. : 422., F.Side ? 553. : -553., 0};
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
    F.HP -= D;
    F.Impact = .23f;
    F.V += Dir * (D > 30 ? 1150 : 365);
    if (!J || !I)
        Shake = J ? .08f : .19f;
    if (F.HP <= 0)
    {
        PopSound(this, 670, 55, .38f);
        F.Wait = 2.5f;
        F.Charging = false;
        F.Fire = 0;
        F.Impact = 0;
        F.HP = 0;
        if (++Points[People[I].Side] >= 7)
            Mode = 2;
    }
}
void AWardHUD::Play(float Dt)
{
    UpdateCall(Dt);
    if (Mode != 1)
        return;
    Left -= Dt;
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
            F.Body->SetActorScale3D(V(FMath::Clamp((F.Wait - 1.76f) * 2.0f, 0.001f, 1.f)));
            F.Body->AddActorWorldOffset((F.V + V(0, 0, 465)) * Dt);
            F.Body->AddActorLocalRotation(R(560 * Dt, 0, 260 * Dt));
            if (F.Wait <= 0)
            {
                F.P = {0, F.Side ? 580. : -580., 0};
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
        F.Impact -= Dt;
        F.Safe -= Dt;
        F.Fire -= Dt;
        F.Power -= Dt;
        F.Dash -= Dt;
        if (F.Cart)
            F.Cart->SetVisibility(F.Dash > 0, true);
        int J = -1;
        double D = 10000;
        for (int K = 0; K < 6; K++)
        {
            if (Private(K))
                continue;
            auto &Q = People[K];
            double Dist = V::Dist(F.P, Q.P);
            if (Q.Side != F.Side && Q.Wait <= 0 && Dist < D)
            {
                J = K;
                D = Dist;
            }
            if (K != I && Dist < 103 && Q.Wait <= 0)
                F.P += (F.P - Q.P).GetSafeNormal() * (103 - Dist) * .38f;
        }
        V Aim = J < 0 ? V(1, 0, 0) : (People[J].P - F.P).GetSafeNormal();
        V Move = Aim * (D > 420 ? 1. : D < 227 ? -.7f : 0.) + V(-Aim.Y, Aim.X, 0) * FMath::Sin(Time * 2 + I) * .71f;
        auto Down = [this](FKey Key) { return PlayerOwner->IsInputKeyDown(Key); };
        if (!I && !Test)
            Move = R(0, ShoulderView ? LookYaw : 0, 0)
                       .RotateVector(V(Down(EKeys::W) - Down(EKeys::S), Down(EKeys::D) - Down(EKeys::A), 0));
        bool Escort = CallState == 1 && (I == Couple[0] || I == Couple[1]);
        bool Attend = CallState == 2 && I == Responder && (I || Test);
        bool Auto = I || Test;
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
            F.Dash = 0;
            F.Safe = .1f;
        }
        if (!Escort && !Attend && J >= 0 && F.Fire <= 0 &&
            (I ? D < 1200 : Test || Down(EKeys::LeftMouseButton) || Down(EKeys::SpaceBar)))
        {
            F.Fire = I ? .93f : .36f;
            F.Charging = true;
        }
        if (F.Charging && F.Fire <= (I ? .62f : .185f))
        {
            F.Charging = false;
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
        if (!Escort && !Attend && J >= 0 && F.Power <= 0 &&
            (I || Test ? D < (F.Job == 0   ? 286
                              : F.Job == 1 ? 490
                                           : 750)
                       : Down(EKeys::LeftShift) || Down(EKeys::E)))
        {
            if (!I)
                PopSound(this, 119, 920, .36f);
            F.Power = I ? 10 : 6;
            if (F.Job == 1)
            {
                F.Dash = .31f;
                F.V = Aim * 1850;
            }
            else
            {
                V Center = F.Job ? People[J].P : F.P;
                for (int K = 0; K < 6; K++)
                    if (People[K].Side != F.Side && V::Dist(Center, People[K].P) < (F.Job ? 189 : 332))
                        Damage(I, K, F.Job ? 32 : 69, (People[K].P - F.P).GetSafeNormal());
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
                Shots.Add({A, Center, V::ZeroVector, F.Job ? -2 : -1, 0});
            }
        }
        if (F.Dash > 0)
            for (int K = 0; K < 6; K++)
                if (People[K].Side != F.Side && V::Dist(F.P, People[K].P) < 158 && People[K].Safe <= 0)
                {
                    Damage(I, K, 45, Aim);
                    People[K].Safe = .38f;
                }
        double Speed = (Escort || Attend) ? 485. : (I ? 260. : 530.);
        F.P += (Move.GetClampedToMaxSize(1) * Speed + F.V) * Dt;
        if (F.Dash <= 0)
            F.V *= FMath::Exp(-Dt * 7);
        F.P = Constrain(Previous, F.P);
        ApplyMotion(F, I, Move.GetClampedToMaxSize(1).Size() * Speed, Dt, Aim);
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
        else if (S.Owner < 0)
        {
            S.Body->SetActorLocationAndRotation(
                S.P + V(0, 0, S.Owner == -2 ? FMath::Max(28.f, 330 - S.Age * 1500) : 112), R(0, S.Age * 650, 0));
            Gone = S.Age > .46f;
        }
        else
        {
            if (WallHit(S.P, 14) || WallHit(S.P - S.V * Dt * .5, 14))
            {
                S.Body->Destroy();
                Shots.RemoveAtSwap(N);
                continue;
            }
            S.Body->SetActorLocationAndRotation(S.P, R(520 * S.Age, 350 * S.Age, 0));
            for (int K = 0; K < 6; K++)
                if (People[K].Side != People[S.Owner].Side && People[K].Wait <= 0 && V::Dist2D(S.P, People[K].P) < 83)
                {
                    Damage(S.Owner, K, S.Owner ? 14 : 22, S.V.GetSafeNormal());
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
    float W = Canvas->SizeX, H = Canvas->SizeY, U = W / 1280;
    auto Bar = [&](float X, float Y, float Width, float Height, FLinearColor C) {
        DrawRect(C, X * W, Y * H, Width * W, Height * H);
    };
    auto Label = [&](const FString &Text, float X, float Y, float Scale, int C = Snow) {
        Scale *= 1.43f;
        float TW, TH;
        UFont *Font = GEngine->GetLargeFont();
        GetTextSize(Text, TW, TH, Font, U * Scale);
        DrawText(Text, Pig(C), X * W - TW * .5f, Y * H, Font, U * Scale);
    };
    FLinearColor BG(.006f, .013f, .028f, .89f);
    if (!Mode)
    {
        Bar(0, 0, 1, .157f, BG);
        Label(TEXT("WARD   /   03     +     NIGHT SHIFT"), .5f, .011f, 1.91f);
        Label(TEXT("精神病棟大乱闘    //    3 v 3"), .5f, .092f, 1.12f, Amber);
        Bar(0, .784f, 1, .216f, BG);
        if (Lineup)
        {
            const TCHAR *Names[] = {TEXT("[1] 悠"), TEXT("[2] 誠"), TEXT("[3] 蓮"), TEXT("[4] 美咲")};
            for (int n = 0; n < 4; n++)
                Label(Names[n], .165 + n * .223, .813, 1.32, n == 3 ? Amber : Snow);
        }
        else
        {
            Label(Lineup ? TEXT("[ 1 ]    悠") : TEXT("[ 1 ]    患者"), .271f, .808f, 1.42f, Coral);
            Label(Lineup ? TEXT("[ 2 ]    誠") : TEXT("[ 2 ]    看護師"), .5f, .808f, 1.42f, Mint);
            Label(Lineup ? TEXT("[ 3 ]    蓮") : TEXT("[ 3 ]    医師"), .729f, .808f, 1.42f, Mint);
        }
        Label(TEXT("TAB   患者を選ぶ / 戻る      WASD  移動      SPACE  攻撃      SHIFT  必殺技       Q  視点"), .5f,
              .918f, .91f);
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
        Bar(P.X / W - .031f, P.Y / H + .002f, .062f * F.HP / 100, .008f, Pig(F.Side ? Mint : Coral));
        if (!I)
            Label(TEXT("YOU"), P.X / W, P.Y / H - .039f, .8f, Amber);
    }
    Bar(.3f, 0, .4f, .097f, BG);
    Label(FString::Printf(TEXT("患者   %d"), Points[0]), .38f, .022f, 1.18f, Coral);
    Label(FString::FromInt(FMath::CeilToInt(Left)), .5f, .015f, 1.52f);
    Label(FString::Printf(TEXT("%d   医療"), Points[1]), .62f, .022f, 1.18f, Mint);
    auto &User = People[0];
    Bar(.02f, .896f, .37f, .077f, BG);
    Label(FString::Printf(TEXT("HP  %d     /     SHIFT   %s"), int(User.HP),
                          User.Power > 0 ? *FString::Printf(TEXT("%.1f"), User.Power) : TEXT("READY")),
          .205f, .91f, 1.08f, Amber);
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
        const TCHAR *Hint = CallState == 1   ? TEXT("消灯後の密会！？  ２人が病室へ移動中")
                            : Responder == 0 ? TEXT("カーテン前で F を押してノック！")
                                             : TEXT("密会中！  看護師が止めに向かう！");
        Label(FString::Printf(TEXT("%d号室    %s    %d秒"), 301 + CallBay, Hint, FMath::CeilToInt(CallTime)), .5, .121,
              .94, Amber);
        V Delta = Door(CallBay) - User.P;
        V Rel = R(0, ShoulderView ? -LookYaw : 0, 0).RotateVector(Delta);
        FVector2D Tip = FVector2D(Rel.Y, -Rel.X).GetSafeNormal();
        FVector2D BasePt(W * .5, H * .5), Arrow = BasePt + Tip * H * .25;
        for (int K : {-1, 1})
            DrawLine(Arrow.X, Arrow.Y, Arrow.X - U * (Tip.X * 20 + K * Tip.Y * 10),
                     Arrow.Y - U * (Tip.Y * 20 - K * Tip.X * 10), Pig(Amber), U * 5);
    }
    else if (NoticeTime > 0 && Mode == 1)
    {
        Bar(.26, .11, .48, .06, BG);
        Label(Notice, .5, .12, 1., Amber);
    }
    if (Mode == 1)
    {
        int Here = Bay(User.P);
        Label(Here < 0 ? FString(TEXT("中央ホール")) : FString::Printf(TEXT("%d号室"), 301 + Here), .87, .92, .9,
              Amber);
    }
    if (User.Wait > 0)
        Label(TEXT("復帰中"), .5f, .43f, 1.5f);
    if (Mode > 1)
    {
        Bar(0, .36f, 1, .27f, BG);
        Label(Mode == 3                                   ? TEXT("PAUSE")
              : Points[0] == Points[1]                    ? TEXT("DRAW")
              : Points[User.Side] > Points[1 - User.Side] ? TEXT("VICTORY")
                                                          : TEXT("DEFEAT"),
              .5f, .385f, 2.05f, Amber);
        Label(Mode == 3 ? TEXT("P    再開       /       B    役を変更")
                        : TEXT("ENTER    再戦       /       B    役を変更"),
              .5f, .53f, 1.1f);
    }
}
void AWardHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Room)
        Build();
    float Dt = FMath::Min(.05f, GetWorld()->GetDeltaSeconds()), Old = Time;
    Time += Dt;
    auto Press = [this](FKey K) { return PlayerOwner->WasInputKeyJustPressed(K); };
    if (Press(EKeys::Escape))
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
        Cam->GetCameraComponent()->SetFieldOfView(Lineup ? 57 : 47);
        Cam->SetActorLocationAndRotation({Lineup ? 184. : 151., 0, Lineup ? 153. : 151.},
                                         R(Lineup ? -1.8 : -2.5, 0, 0));
        if (Press(EKeys::Tab) || (Test && Old < 2 && Time >= 2))
        {
            Lineup = !Lineup;
            RefreshCast();
        }
        int Selected = Lineup && Press(EKeys::Four)                                     ? 3
                       : Press(EKeys::One) || Press(EKeys::Enter) || (Test && Time > 5) ? 0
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
        if (Press(EKeys::P) && Mode != 2)
            Mode = Mode == 3 ? 1 : 3;
        if (Mode == 2 && Press(EKeys::Enter))
            BeginRound(Choice);
        if (Mode == 1)
            Play(Dt);
        Shake = FMath::Max(0.f, Shake - Dt);
        auto P = People[0].P;
        if (Press(EKeys::Q))
            ShoulderView = !ShoulderView;
        if (Test)
            ShoulderView = (Time > 11.2f && Time < 16.9f) || (Time > 20 && Time < 26);
        if (ShoulderView)
        {
            if (People[0].Wait <= 0 && Mode == 1)
                LookYaw = FMath::FixedTurn(LookYaw, float(People[0].Body->GetActorRotation().Yaw), Dt * 248);
            R AimCamera(0, LookYaw, 0);
            V Eye = P + AimCamera.RotateVector(V(-237, 64, 183));
            Eye.X = FMath::Min(786., Eye.X);
            Eye.Y = FMath::Clamp(Eye.Y, -1320., 1320.);
            // Pull the camera forward before it crosses a room partition.
            V Pivot = P + V(0, 0, 173);
            V Ray = Eye - Pivot;
            for (int Step = 1; Step <= 32; ++Step)
            {
                V Sample = Pivot + Ray * (Step / 32.);
                if (FMath::Abs(Sample.Y) < 1050 && WallHit(Sample, 16))
                {
                    Eye = Pivot + Ray * ((Step - 1) / 32.);
                    break;
                }
            }
            Cam->GetCameraComponent()->SetFieldOfView(74);
            Cam->SetActorLocationAndRotation(Eye, (P + AimCamera.RotateVector(V(485, 0, 106)) - Eye).Rotation());
        }
        else
        {
            Cam->GetCameraComponent()->SetFieldOfView(78);
            Cam->SetActorLocationAndRotation({-756 + P.X * .80f, P.Y * .79f, 725 + Shake * 55 * FMath::Sin(Time * 63)},
                                             R(-39, 0, 0));
        }
        if (Mode > 1 && Press(EKeys::B))
        {
            BeginRound(0);
            EndCall(-1);
            Mode = 0;
            for (int I = 0; I < 3; I++)
            {
                Lineup = false;
                Make(I, I);
                People[I + 3].Body->Destroy();
                People[I + 3].Body = nullptr;
            }
        }
    }
    Dividers->SetActorHiddenInGame(!Mode);
    Dividers->SetActorScale3D(V(1, 1, ShoulderView ? 1 : .23));
    for (int J = 0; J < (Mode ? 6 : Lineup ? 4 : 3); J++)
        AnimateFace(J);
    Ceiling->SetActorHiddenInGame(!Mode || !ShoulderView);
    Show();
    if (Test)
    {
        for (int T : {1, 3, 4, 6, 7, 8, 9, 12, 13, 14, 15, 16, 19, 22, 24, 25, 42})
            if (Old < T && Time >= T)
                FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Ward%d.png"), T), true, false);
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
