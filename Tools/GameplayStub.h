#pragma once
// 対戦判定だけを実行する。描画、入力機器、音声、UE の乱数列は再現しない。
#include "BayMathStub.h"
#include "MatchRules.h"
#include "WardQuilt.h"
#include "WardPatrol.h"
#include "WardMoment.h"
#include "SettingsRules.h"
#include "WardSecondary.h"
#include "WardExpression.h"
#include <cstdint>
#include <cstdio>
#include <deque>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#define TEXT(S) S
using TCHAR=char;
using int32=std::int32_t;
using uint32=std::uint32_t;
using FVector=V;
using FRotator=R;
using FKey=int;
struct FVector2D {};
struct FVector4f {};
struct FLinearColor {};
class UProceduralMeshComponent;
template<class T> using TSharedPtr=T*;
constexpr int Ink=0,Steel=0,Snow=0;
namespace EKeys {
    enum {Gamepad_LeftY,Gamepad_LeftX,Gamepad_RightTrigger,Gamepad_FaceButton_Bottom,Gamepad_FaceButton_Left};
}

struct FString : std::string
{
    using std::string::string;
    bool IsEmpty()const{return empty();}
    void Empty(){clear();}
    const char* operator*()const{return c_str();}
    template<class... Args> static FString Printf(const char* format, Args... args)
    {
        char buffer[512];
        const int len=std::snprintf(buffer,sizeof(buffer),format,args...);
        if(len<0 || len>=int(sizeof(buffer))) throw std::runtime_error("Invalid trace line");
        return FString(buffer);
    }
};

template<class T> struct TSet : std::set<T>
{
    void Add(const T& value){this->insert(value);}
    int Num()const{return int(this->size());}
};
template<class T> struct TArray : std::vector<T>
{
    bool IsEmpty()const{return this->empty();}
    int Num()const{return int(this->size());}
    void Reset(){this->clear();}
    void Add(T value){this->push_back(value);}
    void RemoveAtSwap(int i){this->at(i)=this->back();this->pop_back();}
};

// 実ゲームの Test 分岐は乱数に依存しない条件で密会を起動する。
namespace FMath {
    inline int RandRange(int,int){throw std::logic_error("Unexpected live match RNG in WardTest");}
}
struct FRandomStream
{
    std::mt19937 Generator{};
    void Initialize(int seed){Generator.seed(seed);}
    float FRandRange(float lo,float hi){return std::uniform_real_distribution<float>(lo,hi)(Generator);}
    float FRand(){return FRandRange(0,1);}
    int RandRange(int lo,int hi){return std::uniform_int_distribution<int>(lo,hi)(Generator);}
};

struct AActor
{
    bool Hidden=false;
    V Scale=V::OneVector;
    R Rotation{};
    void Destroy(){Hidden=true;}
    void SetActorLocation(V){}
    void SetActorLocationAndRotation(V,R r){Rotation=r;}
    void SetActorScale3D(V s){Scale=s;}
    void SetActorHiddenInGame(bool v){Hidden=v;}
    bool IsHidden()const{return Hidden;}
    void SetVisibility(bool v,bool){Hidden=!v;}
    void AddActorLocalRotation(R r){
        Rotation.pitch+=r.pitch;
        Rotation.yaw+=r.yaw;
        Rotation.roll+=r.roll;
    }
    R GetActorQuat()const{return Rotation;}
    R GetActorRotation()const{return Rotation;}
    V GetActorScale3D()const{return Scale;}
    double GetInputAnalogKeyState(FKey)const{return 0;}
    bool IsInputKeyDown(FKey)const{return false;}
    bool WasInputKeyJustPressed(FKey)const{return false;}
};
using USceneComponent=AActor;

struct AHUD
{
    // 追加のたびに配列が再確保されても、既存のキャラクター参照を壊さない。
    std::deque<AActor> Actors;
    AActor* Root(){return &Actors.emplace_back();}
    AActor* PlayerOwner=Root();
    void Part(AActor*,V,V,int,int=0,float=0,USceneComponent* = nullptr,R=R{}){}
};
struct FContender;
inline void ApplyMotion(FContender&,int,double,float,V,bool=false){}
inline void PopSound(void*,int,int,float){}
inline void WardPatrolPose(FContender&,int,double,bool){}
