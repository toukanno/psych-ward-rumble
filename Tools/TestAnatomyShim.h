#pragma once
// WardMode.cpp の実装はそのまま使い、UEの描画APIへの引数を記録する。描画・素材ロードは行わない。
#include "TestSurface.h"
#include "../Source/Ward/WardPortrait.h"
#include "../Source/Ward/WardApparel.h"
#include "../Source/Ward/WardBodyData.h"
#include "../Source/Ward/WardFabric.h"
#include "../Source/Ward/WardFaceLOD.h"
#include "../Source/Ward/WardScan.h"
#include "../Source/Ward/WardSeam.h"
#include "../Source/Ward/WardShoulder.h"
#include "../Source/Ward/WardTorsoLOD.h"
#include "../Source/Ward/Profiles.inl"
#include "../Source/Ward/PortraitUV.inl"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

using int32=std::int32_t;
constexpr double PI=3.14159265358979323846;
#define TEXT(x) x
template<class T> T&& MoveTemp(T& value){return std::move(value);}
template<class T> struct TArray : WardTest::Array<T>
{
    void Append(std::initializer_list<T> values){this->insert(this->end(),values);}
    T& AddDefaulted_GetRef(){return this->emplace_back();}
};

struct FVector
{
    double X,Y,Z;
    constexpr FVector(double x=0,double y=0,double z=0):X(x),Y(y),Z(z){}
    static const FVector ZeroVector;
    FVector operator+(FVector b)const{return {X+b.X,Y+b.Y,Z+b.Z};}
    FVector operator-(FVector b)const{return {X-b.X,Y-b.Y,Z-b.Z};}
    FVector operator-()const{return {-X,-Y,-Z};}
    FVector operator*(double k)const{return {X*k,Y*k,Z*k};}
    bool operator==(FVector b)const{return X==b.X && Y==b.Y && Z==b.Z;}
    static double DotProduct(FVector a,FVector b){return a.X*b.X+a.Y*b.Y+a.Z*b.Z;}
    static FVector CrossProduct(FVector a,FVector b)
    {
        return {a.Y*b.Z-a.Z*b.Y,a.Z*b.X-a.X*b.Z,a.X*b.Y-a.Y*b.X};
    }
    double SizeSquared()const{return DotProduct(*this,*this);}
    double Size()const{return std::sqrt(SizeSquared());}
    double norm()const{return Size();}
    FVector GetSafeNormal()const{return SizeSquared()<1.e-8?ZeroVector:*this*(1./Size());}
    bool IsNearlyZero()const{return std::max({std::abs(X),std::abs(Y),std::abs(Z)})<=1.e-4;}
};
inline constexpr FVector FVector::ZeroVector{};
using V=FVector;

struct FVector2D
{
    double X,Y;
    constexpr FVector2D(double x=0,double y=0):X(x),Y(y){}
    FVector2D operator+(FVector2D b)const{return {X+b.X,Y+b.Y};}
    FVector2D operator-(FVector2D b)const{return {X-b.X,Y-b.Y};}
    FVector2D operator*(double k)const{return {X*k,Y*k};}
    bool operator==(FVector2D b)const{return X==b.X && Y==b.Y;}
    double Size()const{return std::hypot(X,Y);}
};
struct FLinearColor
{
    float R,G,B,A;
    constexpr FLinearColor(float r=0,float g=0,float b=0,float a=1):R(r),G(g),B(b),A(a){}
    static const FLinearColor White;
    FLinearColor operator+(FLinearColor c)const{return {R+c.R,G+c.G,B+c.B,A+c.A};}
    FLinearColor operator*(float k)const{return {R*k,G*k,B*k,A*k};}
    bool operator==(FLinearColor c)const{return R==c.R && G==c.G && B==c.B && A==c.A;}
};
inline constexpr FLinearColor FLinearColor::White{1,1,1,1};

namespace FMath
{
template<class T>T Min(T a,T b){return std::min(a,b);}
template<class T>T Max(T a,T b){return std::max(a,b);}
template<class T>T Lerp(T a,T b,double t){return a+(b-a)*t;}
inline int Clamp(int a,int l,int h){return std::clamp(a,l,h);}
inline double Clamp(double a,double l,double h){return std::clamp(a,l,h);}
inline double SmoothStep(double a,double b,double x){return WardBody::Smooth(a,b,x);}
inline double Abs(double x){return std::abs(x);}
inline double Cos(double x){return std::cos(x);}
inline double Sin(double x){return std::sin(x);}
inline double Exp(double x){return std::exp(x);}
inline double Square(double x){return x*x;}
}

namespace FCommandLine
{
inline std::string Args;
inline const char* Get(){return Args.c_str();}
}
namespace FParse
{
inline bool Param(const char* args,const char* key)
{
    std::istringstream in(args);
    std::string word;
    while(in>>word)if(word==std::string("-")+key)return true;
    return false;
}
}
struct FString
{
    std::string value;
    const char* operator*()const{return value.c_str();}
    static FString Printf(const char* fmt,int a,int b)
    {
        char name[128];
        const int n=std::snprintf(name,sizeof(name),fmt,a,b);
        if(n<0 || n>=int(sizeof(name)))throw std::runtime_error("Invalid test material path");
        return {name};
    }
};
struct UMaterialInterface {std::string Path;};
struct UTexture2D {std::string Path;};
inline bool MissingBlendMaterial=false, MissingPortrait=false;
template<class T> T* LoadObject(std::nullptr_t,const char* path)
{
    if(MissingBlendMaterial && std::string(path).find("/Game/Real/M_WardFallbackV1_")==0)return nullptr;
    if((MissingPortrait || MissingBlendMaterial) && std::string(path).find("WardWomen")!=std::string::npos)return nullptr;
    static std::map<std::string,T> objects;
    auto &material=objects[path];
    material.Path=path;
    return &material;
}
struct USceneComponent {};
struct FProcMeshTangent {};
enum class ECollisionEnabled {NoCollision};
struct Section
{
    TArray<FVector> Vertices,Normals;
    TArray<FVector2D> UV;
    TArray<FLinearColor> Tint;
    TArray<int32> Indices;
    bool bSectionVisible=true;
    UMaterialInterface *Material=nullptr;
    TArray<FVector2D> BlendUV, FrontUV, SideUV;
};
struct UProceduralMeshComponent : USceneComponent
{
    using Section=::Section;
    std::vector<Section> Sections;
    USceneComponent *Parent=nullptr;
    bool Registered=false,NoCollision=false,CastShadow=true;
    void SetupAttachment(USceneComponent *p){Parent=p;}
    void SetCollisionEnabled(ECollisionEnabled value){NoCollision=value==ECollisionEnabled::NoCollision;}
    void SetCastShadow(bool cast){CastShadow=cast;}
    void CreateMeshSection_LinearColor(int i,const TArray<FVector>& v,const TArray<int32>& indices,
          const TArray<FVector>& normals,const TArray<FVector2D>& uv,const TArray<FLinearColor>& tint,
          const TArray<FProcMeshTangent>&,bool collision,bool srgb)
    {
        if(i!=int(Sections.size()) || collision || srgb)throw std::runtime_error("Unexpected section flags");
        Sections.push_back({v,normals,uv,tint,indices,true,nullptr,{},{},{}});
    }
    void CreateMeshSection_LinearColor(int i,const TArray<FVector>& v,const TArray<int32>& indices,
          const TArray<FVector>& normals,const TArray<FVector2D>& uv,const TArray<FVector2D>& blend,
          const TArray<FVector2D>& uv2,const TArray<FVector2D>& uv3,const TArray<FLinearColor>& tint,
          const TArray<FProcMeshTangent>& tangents,bool collision,bool srgb)
    {
        assert(blend.Num()==v.Num() && uv2.Num()==uv3.Num() && (!uv2.Num() || uv2.Num()==v.Num()));
        CreateMeshSection_LinearColor(i,v,indices,normals,uv,tint,tangents,collision,srgb);
        Sections.at(i).BlendUV=blend;
        Sections.at(i).FrontUV=uv2;
        Sections.at(i).SideUV=uv3;
    }
    Section* GetProcMeshSection(int i){return i>=0 && i<int(Sections.size())?&Sections[i]:nullptr;}
    const Section* GetProcMeshSection(int i)const{return i>=0 && i<int(Sections.size())?&Sections[i]:nullptr;}
    void SetMaterial(int i,UMaterialInterface *m){Sections.at(i).Material=m;}
    UMaterialInterface* GetMaterial(int i)const{return Sections.at(i).Material;}
    void SetMeshSectionVisible(int i,bool visible){Sections.at(i).bSectionVisible=visible;}
    void RegisterComponent(){Registered=true;}
};
struct AActor
{
    std::vector<std::unique_ptr<UProceduralMeshComponent>> Meshes;
    USceneComponent Root;
    USceneComponent* GetRootComponent(){return &Root;}
};
template<class T> T* NewObject(AActor *owner)
{
    return owner->Meshes.emplace_back(std::make_unique<T>()).get();
}
// 靴下の試着用。色トークンは素材へ渡すだけで変換後の色は検証対象にしない。
inline int Pig(int rgb){return rgb;}
struct UMaterialInstanceDynamic : UMaterialInterface
{
    static UMaterialInstanceDynamic *Create(UMaterialInterface *base,void*)
    {
        return LoadObject<UMaterialInstanceDynamic>(nullptr,base->Path.c_str());
    }
    void SetTextureParameterValue(const char*,UTexture2D*){}
    void SetVectorParameterValue(const char*,int){}
};
struct FContender
{
    USceneComponent *Knees[2]{};
    int SockHalves=0,FaceDetailBand=0;
    bool PrepareLowTorso=false,ReducedTorso=false,TorsoPreview=false;
    TArray<UProceduralMeshComponent*> TorsoRimMeshes;
    void SelectTorso(int Quality);
    struct FArmSurface
    {
        UProceduralMeshComponent *Mesh=nullptr;
        int Side=0;
        FVector Pivot;
        TArray<FVector> Rest,Normal,Current,Directions;
        TArray<FVector2D> UV;
        TArray<float> Weights;
    };
    TArray<FArmSurface> Sleeves,TrouserLegs;
};
