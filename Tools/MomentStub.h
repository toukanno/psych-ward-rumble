#pragma once
// リプレイ用の最小限の代役。変換は識別値で照合し、UEの描画やカメラ制御は検証しない。
#include "../Source/Ward/WardMoment.h"
#include <memory>

#define TEXT(value) value
using TCHAR=char;
constexpr int Snow=1;
struct V
{
    double X,Y,Z;
    V(double x=0,double y=0,double z=0):X(x),Y(y),Z(z){}
    V operator+(V v)const{return {X+v.X,Y+v.Y,Z+v.Z};}
    V operator-(V v)const{return {X-v.X,Y-v.Y,Z-v.Z};}
    int Rotation()const{return 0;}
    static const V ZeroVector;
};
inline const V V::ZeroVector{};
struct FTransform {int Id=0; static const FTransform Identity;};
inline const FTransform FTransform::Identity{};
struct AActor
{
    FTransform Pose{};
    bool Hidden=false,Destroyed=false;
    FTransform GetActorTransform()const{return Pose;}
    FTransform GetRelativeTransform()const{return Pose;}
    void SetActorTransform(FTransform value){Pose=value;}
    void SetRelativeTransform(FTransform value){Pose=value;}
    void SetActorHiddenInGame(bool value){Hidden=value;}
    bool IsHidden()const{return Hidden;}
    void SetVisibility(bool value,bool){Hidden=!value;}
    bool IsVisible()const{return !Hidden;}
    void Destroy(){Destroyed=true;}
    void SetActorScale3D(V){}
    void SetActorLocationAndRotation(V,int){}
    AActor* GetCameraComponent(){return this;}
    void SetFieldOfView(double){}
};
template<class T> struct TArray:std::vector<T>
{
    void Add(T value){this->push_back(value);}
    int Num()const{return int(this->size());}
    void Reset(){this->clear();}
};
template<class T> struct Entry {int Key; T Value;};
template<class K,class T> struct TMap:TArray<Entry<T>>
{
    T &FindOrAdd(K key){
        for(auto &e:*this)if(e.Key==key)return e.Value;
        this->Add({key,{}});
        return this->back().Value;
    }
};
template<class T> struct Shared:std::shared_ptr<T>{
    using std::shared_ptr<T>::shared_ptr;
    void Reset(){this->reset();}
};
template<class T> Shared<T> MakeShared(){return Shared<T>(new T());}

struct FContender
{
    AActor *Body{},*Arms[2]{},*Elbows[2]{},*Legs[2]{},*Knees[2]{},*Cart{},*QuiltRoot{};
    struct {double Offset=0.;} Secondary;
    int Job=0;
    V P;
    void SkinArms(double cloth){Secondary.Offset=cloth;}
};
namespace WardCargo {template<class Emit> void Pillow(int j,Emit emit){emit(V{},j,1);}}
struct AWardHUD
{
    std::deque<AActor> Actors;
    AActor *Root(){return &Actors.emplace_back();}
    AActor *Curtain=Root(),*Dividers=Root(),*Ceiling=Root(),*Cam=Root();
    FContender People[6];
    struct {AActor *Body=nullptr;} Cargo[18];
    struct Shot {AActor *Body; int Owner; bool Reflected;};
    TArray<Shot> Shots;
    Shared<struct FWardHighlights> Highlights;
    bool Test=false,ReviewMoment=false,Series=false,Practice=false,BehindCurtain[6]{};
    bool Private(int i)const{return BehindCurtain[i];}
    int Mode=1;
    double RoundTime=0.;
    void Part(AActor*,V,V,int,int){}
    void DressShot(AActor*,int){}
    void ResetMoments();
    void MarkMoment(WardMoment::Kind,V);
    void RecordMoment();
    bool ViewingMoment()const;
    void ToggleMoment();
    void StepMoment(float);
    AWardHUD(){
        for(auto &p:People){
            p.Body=Root();
            for(int i=0;i<2;++i){
                p.Arms[i]=Root(); p.Elbows[i]=Root(); p.Legs[i]=Root(); p.Knees[i]=Root();
            }
        }
    }
};
