#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "WardMode.generated.h"

UCLASS()
class AWardMode : public AGameModeBase
{
    GENERATED_BODY()
  public:
    AWardMode();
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
    double FaceScale = 1;
    TArray<FVector2D> FaceUV, CollarUV, Pores;
    TArray<FLinearColor> Complexion;
    TArray<int> EyeIndices;
    TArray<FVector> EyeNormals, EyeCenters;
    TArray<FVector2D> IrisUV, WhiteUV;
    TArray<FLinearColor> EyeTint;
    TArray<FVector4f> Muscles;
    bool Fitted = false, Charging = false;
    float LastFace = -1, Blend = 0;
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
    float LookYaw = 0;
    AActor *Root();
    USceneComponent *Joint(AActor *A, USceneComponent *Parent, FVector Pos);
    UStaticMeshComponent *Part(AActor *A, FVector P, FVector Size, int Color, int Shape = 0, float Glow = 0,
                               USceneComponent *Parent = nullptr, FRotator Rot = FRotator::ZeroRotator);
    void Build();
    void Make(int I, int Job);
    void BeginRound(int K);
    void Play(float Dt);
    void Damage(int I, int J, float D, FVector Dir);
    void Show();

  public:
    virtual void DrawHUD() override;
};
