#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "WardSecondary.h"
#include "WardExpression.h"
#include "WardCorridor.h"
#include "WardQuilt.h"
#include "WardPatrol.h"
#include "WardMoment.h"
#include "WardHandheld.h"
#include "WardMode.generated.h"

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
    USceneComponent *Cart = nullptr, *QuiltRoot = nullptr;
    WardQuilt::Guard Quilt;
    USceneComponent *Head = nullptr;
    class UProceduralMeshComponent *Skin = nullptr;
    TArray<FVector> Neutral, Normal, BindPose;
    TArray<int32> BindIndices;
    TArray<float> NeckAnchor;
    TArray<int> FaceRimSlots;
    TArray<int32> RimVertices;
    TArray<UProceduralMeshComponent*> TorsoRimMeshes;
    TArray<uint32> TorsoNearIndices, TorsoFarIndices;
    bool ReducedTorso = false;
    double FaceScale = 1, BodyScale = .145;
    bool ProfileUV = false;
    // V4のUV2は横顔、UV3のXは歯、Yは横顔の混合率。V3以前のUV2は肌の微細な凹凸。
    TArray<FVector2D> FaceUV, CollarUV, DetailUV, FaceMasks;
    TArray<FLinearColor> Complexion;
    TArray<int> EyeIndices;
    TArray<FVector> EyeNormals;
    FVector EyeAxes = FVector(1.);
    FVector EyeCenters[2]{};
    TArray<FVector2D> IrisUV, WhiteUV;
    TArray<FLinearColor> EyeTint;
    TArray<FVector4f> Muscles;
    struct FArmSurface
    {
        class UProceduralMeshComponent *Mesh = nullptr;
        TArray<FVector> Rest, Normal, Current, Directions;
        TArray<FVector2D> UV;
        TArray<FLinearColor> Tint;
        TArray<float> Weights;
        FVector Pivot;
        int Side = 0;
        FQuat LastBend = FQuat::Identity;
        bool HasBend = false;
        double LastCloth = 0.;
    };
    TArray<FArmSurface> Sleeves, TrouserLegs;
    void SkinArms(double Cloth = 0.);
    USceneComponent *GroomRoot = nullptr;
    WardSecondary::Spring Secondary;
    WardExpression::Breathing Breath;
    WardExpression::Focus Attention;
    float SpawnAge = 100;
    bool SpecialHit = false;
    float Windup = 0;
    FVector Drive{};
    int Target = -1, KOs = 0, Knocks = 0;
    bool Fitted = false, Charging = false;
    float LastFace = -1, Blend = 0;
    int FaceDetailBand = 0;
    bool PortraitReady = false, SkinPreviewReady = false, StudyReady = false;
    int StudyMouth = 0, StudyBrow = 0;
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
    double Distance = 0;
    bool Reflected = false;
};

UCLASS()
class AWardHUD : public AHUD
{
    GENERATED_BODY()
    AActor *Room = nullptr, *Ceiling = nullptr;
    class ACameraActor *Cam = nullptr;
    UPROPERTY() TObjectPtr<UMaterialInterface> Base;
    UPROPERTY() TMap<uint64, UMaterialInstanceDynamic *> Paints;
    FContender People[6];
    TSharedPtr<struct FWardRig> Rigs[6];
    TArray<FPropShot> Shots;
    struct FWardCargo { AActor *Body=nullptr; FVector Origin{}, Toss{}; float Age=0.f; };
    FWardCargo Cargo[18]{};
    void LoadCargo(FContender &F);
    void SpillCargo(int I);
    void StepCargo(float Dt);
    void ResetCargo();
    void MakeQuilt(FContender &F);
    void PoseQuilt(FContender &F);
    WardPatrol::State Patrol;
    bool QuiltPressed = false;
    void DressShot(AActor *A, int Kind);
    void MarkMoment(WardMoment::Kind Event, FVector Focus);
    void ResetMoments();
    TSharedPtr<struct FWardHighlights> Highlights;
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
    void AnimateFace(int I, const FRotator* Probe = nullptr);
    int Choice = 0, Mode = 0, Points[2]{};
    double Left = 90;
    float Time = 0, RoundTime = 0, Shake = 0;
    FVector LastWallImpact=FVector::ZeroVector;
    float WallFlash=0;
    bool HasCallShot = false, Test = false, ShoulderView = false;
    float LookYaw = 0, ArmLength = 1.f;
    float Flash = 0;
    FString Callout;
    float HitClock = 0, LastAngle = 0;
    int Cursor = 0, Options[24]{};
    int RoundTarget = 7, RoundDuration = 90, RoundArena = 0;
    bool RoundSaved = false, PreferencesSaved = true;
    AActor *Lounge = nullptr;
    void FinishRound();
    bool WallHit(FVector P, double Margin) const;
    float WallFraction(FVector A, FVector B, double Width = 14) const;
    bool Sight(FVector A, FVector B, double Width = 14) const;
    bool InReach(FVector P, int RoomId) const;
    FVector Constrain(FVector Start, FVector End) const;
    FVector SeparateFighter(FVector Start, FVector Push, bool Ally) const;
    double KnockScale(FVector P, float Wait, const FQuat& Attitude) const;
    FVector BehindPlayer(FVector P, FRotator Direction, double Side, float Dt, float& Length) const;
    FVector SafeSpawn(int I) const;
    float CamPitch = 0, ManualHold = 0;
    bool Choosing = false, EditKeys = false, TitleSettings = false;
    FKey Bound[11];
    int ActionIndex = 0;
    FString KeyMessage;
    bool KeyMap(bool Load);
    void ChangeKeys();
    FString KeyName(int i) const;
    bool CaptureOff = false;
    bool Pad = false, InputMethodKnown = false;
    bool ReadyToKnock() const;
    void Settings();
    float ShakeLevel = 1, ViewFov = 74, Zoom = 1, ShoulderSide = 1, SoundLevel = 1, TurnRate = 248, TextSize = 1;
    bool HighContrast = false, NoCall = false, Practice = false, AutoFire = false;
    int MenuIndex = 0;
    void Preferences(bool Write);
    void RecordQA();
    void DrawComedyQA();
    bool StageComedy(int Scene);
    int ComedyFrame = 0;
    bool ReviewMoment = false;
    void SeriesStep();
    void MatrixStep();
    int ProjectileContact(int ShooterIndex, FVector Old, FVector Next, bool FirstStep, double &Fraction, bool Reflected=false) const;
    bool Series = false, Matrix = false, IdleTrial = false;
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
    void DrawFacilityQA();
    void DrawHandQA();
    void InstallFittings(AActor *Host, USceneComponent *Mount, WardCorridor::Group Group);
    USceneComponent *ExamLeaves[2]{};
    WardCorridor::AutoDoor ExamDoor;
    void ApplyDetailQuality();
    TArray<TWeakObjectPtr<UStaticMeshComponent>> DistantDecor;
    void ApplyLighting();
    void UpdateAtmosphere();
    USpotLightComponent *Torch = nullptr;
    AExponentialHeightFog *AtmosphericFog = nullptr;
    UInstancedStaticMeshComponent *RainMesh = nullptr, *DustMesh = nullptr;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> WindowSheen;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> WestSky;
    struct FWardDrop { FVector Base; FRotator Rotation; float Phase, Speed; };
    TArray<FWardDrop> RainDrops;
    TArray<FVector> DustOrigins;
    float LastAtmosphereUpdate = -1.f;
    struct FWardLight { UPointLightComponent *Component; FLinearColor Color; float Intensity; };
    TArray<FWardLight> WardLights;
    TArray<USpotLightComponent*> DayRays;
    int LastDrawnMode = -1;
    float TransitionFade = 0.f;
    bool bHandheld = false;
    WardHandheld::Meter HandheldMeter;
    void BeginRound(int K);
    void AdvanceMatch(float Elapsed);
    void Play(float Dt);
    void Damage(int I, int J, float D, FVector Dir);
    void Show();
    void RecordMoment();
    void ToggleMoment();
    void StepMoment(float Dt);
    bool ViewingMoment() const;

  public:
    virtual void DrawHUD() override;
};
