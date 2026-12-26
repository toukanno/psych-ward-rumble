#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "WardMode.generated.h"

class UProceduralMeshComponent;
class UPointLightComponent;
class USpotLightComponent;
class AExponentialHeightFog;
class UInstancedStaticMeshComponent;

UCLASS()
class AWardMode : public AGameModeBase
{
    GENERATED_BODY()
  public:
    AWardMode();
    UFUNCTION(BlueprintCallable, Category = "Ward")
    static bool BakeExpressions(int32 Style);
    UFUNCTION(BlueprintCallable, Category = "Ward")
    static bool BuildWardGroom(int32 Style, UMaterialInterface *HairMaterial);
};

struct FContender
{
    AActor *Body = nullptr;
    USceneComponent *Knees[2]{}, *Elbows[2]{};
    USceneComponent *Legs[2]{};
    USceneComponent *Arms[2]{};
    FVector P{}, V{};
    USceneComponent *Cart = nullptr;
    USceneComponent *Head = nullptr;
    class UProceduralMeshComponent *Skin = nullptr;
    TArray<FVector> Neutral, Normal, BindPose;
    TArray<int32> BindIndices;
    TArray<float> NeckAnchor;
    TArray<int> FaceRimSlots;
    TArray<uint8> FaceRimBack;
    TSharedPtr<struct FWardFaceDetails> FaceDetails;
    TSharedPtr<struct FWardSecondary> Secondary;
    int SockHalves=0;
    bool SeamReady=false, FittedGroom=false;
    TArray<UProceduralMeshComponent*> TorsoRimMeshes;
    bool PrepareLowTorso=false, ReducedTorso=false, TorsoPreview=false;
    void SelectTorso(int Quality);
    double FaceScale = 1, BodyScale = .145;
    TArray<FVector2D> FaceUV, CollarUV, Pores, ViewMix;
    TArray<FLinearColor> Complexion;
    TArray<int> EyeIndices;
    TArray<FVector> EyeNormals, EyeCenters;
    TArray<FVector2D> IrisUV, WhiteUV;
    TArray<FLinearColor> EyeTint;
    TArray<FVector4f> Muscles;
    struct FArmSurface
    {
        class UProceduralMeshComponent *Mesh = nullptr;
        TArray<FVector> Rest, Normal, Current, Directions;
        TArray<FVector2D> UV;
        TArray<float> Weights;
        FVector Pivot;
        int Side = 0;
        FQuat LastBend = FQuat::Identity;
        bool HasBend = false;
    };
    TArray<FArmSurface> Sleeves, TrouserLegs;
    void SkinArms(double Dt=0., double Speed=0.);
    float SpawnAge = 100;
    bool SpecialHit = false;
    float Windup = 0;
    FVector Drive{};
    int Target = -1, KOs = 0, Knocks = 0;
    bool Fitted = false, Charging = false, SkinPreviewReady = false;
    float LastFace = -1, Blend = 0;
    int FaceDetailBand = 0;
    int Portrait = 0;
    float Impact = 0;
    float HP = 100, Wait = 0, Fire = 0, Power = 0, Safe = 0, Dash = 0, Walk = 0;
    int Job = 0, Side = 0;
};

struct FPropShot
{
    AActor *Body;
    FVector P, V;
    int Owner;
    float Age;
    int Caster = -1;
    bool Landed = false, Connected = false;
};

UCLASS()
class AWardHUD : public AHUD
{
    GENERATED_BODY()
    AActor *Room = nullptr, *Ceiling = nullptr;
    class ACameraActor *Cam = nullptr;
    UPROPERTY() TObjectPtr<UMaterialInterface> Base;
    UPROPERTY() TMap<uint64, UMaterialInstanceDynamic *> Paints;
    int32 PaintRequests=0;
    FContender People[6];
    TSharedPtr<struct FWardRig> Rigs[6];
    TArray<FPropShot> Shots;
    bool Lineup = false;
    int Lead = 0;
    AActor *Dividers = nullptr, *Curtain = nullptr;
    int CallState = 0, CallBay = 0, Responder = -1, Couple[2] = {1, 2};
    float CallTime = 0, NextCall = 85, NoticeTime = 0;
    FString Notice;
    void BuildBays();
    void UpdateCall(float Dt);
    void EndCall(int Side);
    bool Private(int I) const;
    void RefreshCast();
    void AnimateFace(int I);
    int Choice = 0, Mode = 0, Points[2]{};
    float Time = 0, Left = 90, Shake = 0;
    bool HasCallShot = false, Test = false, ShoulderView = false;
    float LookYaw = 0, ArmLength = 1.f;
    float Flash = 0;
    FString Callout;
    float HitClock = 0, LastAngle = 0;
    int Cursor = 0, Options[21]{};
    float CamPitch = 0, ManualHold = 0;
    bool Choosing = false, EditKeys = false;
    FKey Bound[10];
    int ActionIndex = 0;
    FString KeyMessage;
    void KeyMap(bool Load);
    void ChangeKeys();
    FString KeyName(int i) const;
    bool CaptureOff = false;
    bool Pad = false;
    bool ReadyToKnock() const;
    void Settings();
    float ShakeLevel = 1, ViewFov = 74, Zoom = 1, ShoulderSide = 1, SoundLevel = 1, TurnRate = 248, TextSize = 1;
    bool HighContrast = false, NoCall = false, Practice = false, AutoFire = false;
    int MenuIndex = 0;
    void Preferences(bool Write);
    void RecordQA();
    void SeriesStep();
    bool Series = false, IdleTrial = false;
    int Deal[2]{}, Casts[3]{}, Hits[3]{}, RepeatKO = 0, ShotCount = 0, FirstSide = -1, Streak[2]{}, BestRun[2]{};
    FRandomStream MatchRandom;
    void Award(int Side);
    int MatchCode = 0;
    bool ReplaySeed = false;
    AActor *Root();
    USceneComponent *Joint(AActor *A, USceneComponent *Parent, FVector Pos);
    UStaticMeshComponent *Part(AActor *A, FVector P, FVector Size, int Color, int Shape = 0, float Glow = 0,
                               USceneComponent *Parent = nullptr, FRotator Rot = FRotator::ZeroRotator);
    void Build();
    void Make(int I, int Job, int PortraitOverride = -1);
    void DrawVisualQA();
    void DrawEnvironmentQA();
    void DrawPoseQA();
    void DrawDoorQA();
    void DrawFacilityQA();
    void DrawHandQA();
    void ApplyLighting();
    void UpdateAtmosphere();
    void ApplyDetailQuality();
    TArray<TWeakObjectPtr<UStaticMeshComponent>> DistantDecor;
    USpotLightComponent *Torch = nullptr;
    AExponentialHeightFog *AtmosphericFog = nullptr;
    UInstancedStaticMeshComponent *RainMesh = nullptr, *DustMesh = nullptr;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> WindowSheen;
    struct FWardDrop { FVector Base; FRotator Rotation; float Phase, Speed; };
    TArray<FWardDrop> RainDrops;
    TArray<FVector> DustOrigins;
    float LastAtmosphereUpdate = -1.f;
    struct FWardLight { UPointLightComponent *Component; FLinearColor Color; float Intensity; };
    TArray<FWardLight> WardLights;
    int32 DriftLight=-1;
    TArray<USpotLightComponent*> DayRays;
    int LastDrawnMode = -1;
    float TransitionFade = 0.f;
    void BeginRound(int K);
    void Play(float Dt);
    void Damage(int I, int J, float D, FVector Dir);
    void Show();

  public:
    virtual void DrawHUD() override;
};
