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
                                                   : Color == 0x779098 || Color == 0x849da2 ? .165f
                                                                                            : .38f);
    }
    C->SetMaterial(0, M);
    C->SetCastShadow(!Glow);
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
    for (int X = -12; X < 10; X++)
        for (int Y = -14; Y < 14; Y++)
            B({X * 100. + 50, Y * 100. + 50, -3}, {99.35f, 99.35f, 6}, (X + Y) % 2 ? 0x779098 : 0x849da2);
    B({0, 0, 1185}, {2500, 2900, 10}, 0x405164);
    for (int S : {-1, 1})
    {
        double Y = S * 1350.;
        B({0, Y, 330}, {2400, 24, 670}, 0x90abba);
        B({0, Y - S * 14, 72}, {2400, 6, 144}, 0x225469);
        for (double Z : {12., 107., 151.})
            B({0, Y - S * 19, Z}, {2400, 8, 9}, Z == 151 ? Mint : Steel);
        for (int J = -2; J < 3; J++)
        {
            double X = J * 410.;
            B({X, Y - S * 21, 217}, {326, 8, 233}, Ink);
            B({X, Y - S * 26, 218}, {310, 5, 220}, 0x4281b5, 0, .8f);
            for (int K = 0; K < 8; K++)
                B({X, Y - S * 33, 125. + K * 27}, {314, 11, 7}, Steel);
            B({X, Y - S * 34, 223}, {8, 12, 230}, Ink);
        }
        B({0, S * 1030., .5f}, {1930, 12, 1}, S > 0 ? Mint : Coral);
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
            B({X, W - S * 35, 86}, {110, 136, 12}, 0x36a3ac);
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
    B({982, 0, 345}, {30, 2900, 700}, 0xa2bcc3);
    B({958, 0, 74}, {20, 2800, 148}, 0x22546a);
    for (double Z : {10., 101., 150.})
        B({944, 0, Z}, {10, 2800, 9}, Z == 150 ? Mint : Steel);
    for (int J = -2; J <= 2; J++)
    {
        double Y = J * 523.;
        B({926, Y, 158}, {35, 312, 316}, Ink);
        for (int S : {-1, 1})
        {
            double W = Y + S * 72;
            B({903, W, 150}, {16, 142, 296}, J == 0 ? 0x186070 : 0x427985);
            B({892, W, 213}, {9, 82, 98}, Steel);
            B({885, W, 213}, {7, 70, 86}, 0x5ac2d2, 0, .6f);
            B({890, W, 45}, {10, 134, 67}, Steel);
            B({878, Y + S * 22, 120}, {12, 7, 58}, Steel);
        }
        B({901, Y, 337}, {16, 237, 43}, Ink);
        Sign({890, Y, 322}, *FString::Printf(TEXT("WARD   3%d"), J + 3), 38, Snow);
        B({905, Y, 369}, {15, 215, 6}, J ? Mint : Amber, 0, 5);
        B({924, Y + 207, 215}, {15, 64, 18}, Snow, 0, 2);
        B({924, Y + 207, 215}, {15, 18, 64}, Snow, 0, 2);
        Light({764, Y, 311}, J ? 0x75cbff : 0xff9653, 2400, 495, false);
    }
    for (int X = -1; X <= 1; X++)
        for (int J = -1; J <= 1; J++)
        {
            double U = X * 606., Y = J * 808.;
            B({U, Y, 1069}, {180, 53, 9}, Ink);
            B({U, Y, 1062}, {170, 44, 6}, Snow, 0, 6);
            Light({U, Y, 408}, J < 0 ? 0xffc39c : J > 0 ? 0x85dfff : 0xf2faff, 9600, 1040, J == 0);
        }
    for (int J = -5; J <= 5; J++)
        B({J * 125., 0, 1}, {73, 6, 2}, Snow);
    for (int K = 0; K < 3; K++)
        Make(K, K);
    Light({-320, -130, 244}, 0xffdfbb, 5400, 720, false);
    Light({-230, 340, 278}, 0xb5ebff, 2850, 610, false);
    Light({191, 22, 252}, 0x75deff, 4300, 575, false);
    Test = FParse::Param(FCommandLine::Get(), TEXT("WardTest"));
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
        Part(A, {14, 0, 39}, {138, 121, 51}, Mint, 0, 0, F.Cart);
        Part(A, {14, 0, 65}, {145, 128, 7}, Steel, 0, 0, F.Cart);
        for (int U : {-1, 1})
            for (int H : {-1, 1})
                Part(A, {14. + U * 50, H * 52., 15}, {34, 16, 34}, Ink, 1, 0, F.Cart);
        Part(A, {84, 0, 39}, {5, 37, 12}, Snow, 0, 1, F.Cart);
        Part(A, {84, 0, 39}, {5, 12, 37}, Snow, 0, 1, F.Cart);
        F.Cart->SetVisibility(false, true);
    }
    int Skin = Job == 2 ? 0xc8875f : 0xffbb8e, Hair = Job == 1 ? 0x4c1930 : Job ? 0x465367 : 0x50261f;
    int Shirt = Job == 1 ? 0x00899d : Job ? Snow : Coral;
    auto B = [&](V P, V S, int C, int T = 1, USceneComponent *Parent = nullptr, R Rot = R::ZeroRotator) {
        return Part(A, P, S, C, T, 0, Parent, Rot);
    };
    B({0, 0, 79}, {59, 80, 87}, Shirt);
    B({0, 0, 53}, {50, 68, 32}, Job ? Ink : Coral);
    B({0, 0, 111}, {46, 52, 24}, Skin);
    B({0, 0, 149}, {94, 103, 94}, Skin);
    B({-13, 0, 166}, {91, 109, 83}, Hair);
    for (int J = -3; J <= 3; J++)
        B({26. - 1.7f * J * J, J * 13., 182. + J * 1.5f}, {43, 28, 38}, Hair, 1, nullptr, R(0, 0, -24));
    for (int S : {-1, 1})
    {
        double Y = S * 19.;
        B({0, S * 49., 148}, {20, 17, 27}, Skin);
        B({42, Y, 152}, {12, 15, 23}, Ink);
        B({48, Y - 2, 157}, {3, 5, 6}, Snow);
        B({40, Y, 166}, {10, 25, 7}, Hair, 1, nullptr, R(0, 0, -S * 17));
        B({39, S * 29., 138}, {7, 16, 7}, 0xf17e69);
        if (Job == 2)
        {
            B({44, Y, 152}, {11, 39, 37}, Ink);
            B({48, Y, 152}, {8, 32, 30}, 0x9edbe5);
            B({53, Y, 152}, {6, 11, 19}, Ink);
            B({53, Y - 5, 159}, {4, 6, 6}, Snow);
            B({22, S * 39., 153}, {52, 5, 6}, Ink, 0);
            B({29, S * 14., 86}, {9, 13, 54}, Snow, 1, nullptr, R(0, 0, -S * 24));
        }
        if (Job == 0)
            B({26, S * 14., 78}, {6, 6, 63}, 0xffc282);
        int K = S > 0;
        auto Leg = F.Legs[K] = Joint(A, A->GetRootComponent(), {0, Y, 54});
        B({0, 0, -22}, {27, 30, 65}, Job ? 0x214363 : Coral, 1, Leg);
        B({6, 0, -42}, {46, 33, 24}, Job ? Snow : Ink, 1, Leg);
        B({7, 0, -49}, {47, 34, 11}, Job ? Ink : Snow, 1, Leg);
        auto Arm = F.Arms[K] = Joint(A, A->GetRootComponent(), {0, S * 39., 97});
        B({0, 0, -15}, {31, 31, 54}, Shirt, 1, Arm);
        B({6, 0, -33}, {25, 26, 44}, Job == 2 ? Snow : Skin, 1, Arm, R(24, 0, 0));
        B({16, 0, -50}, {31, 28, 30}, Job == 1 ? Mint : Skin, 1, Arm);
        if (K)
        {
            if (!Job)
            {
                B({18, 9, -65}, {27, 57, 82}, Snow, 1, Arm);
                for (int U : {-1, 1})
                    for (int H : {-1, 1})
                        B({18, 9 + U * 22., -65 + H * 32.}, {15, 15, 21}, Snow, 1, Arm);
            }
            else if (Job == 1)
            {
                B({19, 0, -72}, {23, 23, 60}, Snow, 2, Arm);
                B({19, 0, -105}, {25, 25, 11}, Mint, 2, Arm);
            }
            else
            {
                B({18, 0, -62}, {17, 17, 59}, 0x88332c, 2, Arm);
                B({18, 0, -92}, {48, 48, 15}, Coral, 2, Arm);
                B({18, 0, -102}, {45, 45, 7}, Ink, 2, Arm);
            }
        }
    }
    B({46, 0, 142}, {10, 12, 9}, Skin);
    B({42, 0, 131}, {9, 29, 13}, 0x651d2c);
    B({46, 0, 133}, {5, 23, 6}, Snow);
    if (Job == 1)
    {
        B({-48, 0, 167}, {56, 65, 72}, Hair);
        B({0, 0, 204}, {74, 86, 28}, Snow, 2);
        B({38, 0, 205}, {4, 22, 7}, Mint, 0);
        B({38, 0, 205}, {4, 7, 22}, Mint, 0);
    }
    if (Job == 2)
    {
        B({46, 0, 153}, {6, 12, 5}, Ink, 0);
        B({29, 0, 85}, {9, 12, 46}, Ink);
        B({34, 0, 96}, {10, 12, 16}, Coral);
    }
    if (Job)
    {
        B({28, -19, 82}, {5, 21, 19}, Snow, 0);
        B({31, -19, 85}, {2, 16, 5}, Mint, 0);
    }
    else
        for (int J = 0; J < 4; J++)
            B({29, 0, 62. + J * 10}, {5, 6, 6}, Snow);
}
void AWardHUD::BeginRound(int K)
{
    PopSound(this, 250, 1050, .29f);
    Choice = K;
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
        F.P = {I % 3 == 0 ? 0. : I % 3 == 1 ? -422. : 422., F.Side ? 825. : -825., 0};
        F.Body->SetActorLocation(F.P);
    }
}
void AWardHUD::Damage(int I, int J, float D, V Dir)
{
    auto &F = People[J];
    if (F.Safe > 0 || F.Wait > 0 || F.Dash > 0 || Mode != 1)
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
        F.Impact = 0;
        F.HP = 0;
        if (++Points[People[I].Side] >= 7)
            Mode = 2;
    }
}
void AWardHUD::Play(float Dt)
{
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
            F.Body->SetActorScale3D(V(FMath::Clamp((F.Wait-1.76f)*2.0f,0.001f,1.f)));
            F.Body->AddActorWorldOffset((F.V + V(0, 0, 465)) * Dt);
            F.Body->AddActorLocalRotation(R(560 * Dt, 0, 260 * Dt));
            if (F.Wait <= 0)
            {
                F.P = {0, F.Side ? 948. : -948., 0};
                F.V = V::ZeroVector;
                F.Body->SetActorScale3D(V::OneVector); F.HP = 100;
                F.Safe = 1.5f;
            }
            continue;
        }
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
            Move = V(Down(EKeys::W) - Down(EKeys::S), Down(EKeys::D) - Down(EKeys::A), 0);
        if (J >= 0 && F.Fire <= 0 && (I ? D < 1200 : Test || Down(EKeys::LeftMouseButton) || Down(EKeys::SpaceBar)))
        {
            auto A = Root();
            if (!F.Job)
                Part(A, {0, 0, 0}, {52, 69, 28}, Snow, 1);
            else
                Part(A, {0, 0, 0}, {35, 35, 52}, F.Job == 1 ? Mint : Coral, 2, .55f);
            Part(A, {0, 0, 0}, {54, 18, 18}, F.Side ? Mint : Coral, 1, 2);
            A->SetActorLocation(F.P + V(0, 0, 110));
            Shots.Add({A, F.P + V(0, 0, 110), Aim * 1280, I, 0});
            if (!I)
                PopSound(this, 330, 620, .075f);
            F.Fire = I ? .93f : .32f;
        }
        if (J >= 0 && F.Power <= 0 &&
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
                    Part(A, {0, 0, 0}, {336, 336, 55}, Coral, 2);
                    Part(A, {0, 0, 94}, {106, 106, 150}, Ink, 2);
                }
                else
                    for (int K = 0; K < 8; K++)
                        Part(A, R(0, K * 45, 0).RotateVector(V(244, 0, 0)), {102, 122, 51}, Snow, 1);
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
        F.P += (Move.GetClampedToMaxSize(1) * (I ? 260 : 530) + F.V) * Dt;
        if (F.Dash <= 0)
            F.V *= FMath::Exp(-Dt * 7);
        F.P.X = FMath::Clamp(F.P.X, -710., 708.);
        F.P.Y = FMath::Clamp(F.P.Y, -1000., 1000.);
        F.Walk += Dt * 12;
        float Stride = Move.Size() > .1f ? FMath::Sin(F.Walk) * 37 : 0;
        F.Body->SetActorLocationAndRotation(F.P + V(0, 0, FMath::Abs(Stride) * .23f), R(0, Aim.Rotation().Yaw, 0));
        for (int K : {0, 1})
        {
            F.Legs[K]->SetRelativeRotation(R(K ? Stride : -Stride, 0, 0));
            F.Arms[K]->SetRelativeRotation(R(K ? (F.Fire > (I ? .7f : .18f) ? 98 : 42) - Stride * .4f : Stride, 0, 0));
        }
    }
    for (int N = Shots.Num() - 1; N >= 0; N--)
    {
        auto &S = Shots[N];
        S.Age += Dt;
        S.P += S.V * Dt;
        bool Gone = S.Age > 1.64f;
        if (S.Owner < 0)
        {
            S.Body->SetActorLocationAndRotation(
                S.P + V(0, 0, S.Owner == -2 ? FMath::Max(24.f, 330 - S.Age * 1500) : 112), R(0, S.Age * 650, 0));
            Gone = S.Age > .46f;
        }
        else
        {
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
        Label(TEXT("[ 1 ]    患者"), .271f, .808f, 1.42f, Coral);
        Label(TEXT("[ 2 ]    看護師"), .5f, .808f, 1.42f, Mint);
        Label(TEXT("[ 3 ]    医師"), .729f, .808f, 1.42f, Mint);
        Label(TEXT("WASD   移動        SPACE   攻撃        SHIFT   必殺技         7 KO で勝利"), .5f, .918f, .91f);
        return;
    }
    for (int I = 0; I < 6; I++)
    {
        auto &F = People[I];
        if (F.Wait > 0)
            continue;
        auto P = Project(F.P + V(0, 0, 249));
        if (P.Z <= 0 || P.X < 0 || P.X > W)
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
        for (int I = 0; I < 3; I++)
        {
            People[I].Body->SetActorLocationAndRotation({0, (I - 1) * 198., 3 + 3 * FMath::Sin(Time * 3 + I)},
                                                        R(0, 180 + (I - 1) * 15, 0));
            People[I].Arms[1]->SetRelativeRotation(R(47 + 14 * FMath::Sin(Time * 2 + I), 0, -16));
        }
        Cam->GetCameraComponent()->SetFieldOfView(54);
        Cam->SetActorLocationAndRotation({-824, 0, 117}, R(-.6f, 0, 0));
        if (Press(EKeys::One) || Press(EKeys::Enter) || (Test && Time > 5))
            BeginRound(0);
        else if (Press(EKeys::Two))
            BeginRound(1);
        else if (Press(EKeys::Three))
            BeginRound(2);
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
        Cam->GetCameraComponent()->SetFieldOfView(78);
        Cam->SetActorLocationAndRotation({-1040 + P.X * .81f, P.Y * .65f, 798 + Shake * 80 * FMath::Sin(Time * 93)},
                                         R(-34, 0, 0));
        if (Mode > 1 && Press(EKeys::B))
        {
            BeginRound(0);
            Mode = 0;
            for (int I = 0; I < 3; I++)
            {
                Make(I, I);
                People[I + 3].Body->Destroy();
                People[I + 3].Body = nullptr;
            }
        }
    }
    Show();
    if (Test)
    {
        for (int T : {4, 7, 9, 13, 15, 19, 22, 42})
            if (Old < T && Time >= T)
                FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Ward%d.png"), T), true, false);
        if (Old < 11 && Time >= 11)
            BeginRound(1);
        if (Old < 17 && Time >= 17)
            BeginRound(2);
        if (Time > 44)
            PlayerOwner->ConsoleCommand(TEXT("quit"));
    }
}
