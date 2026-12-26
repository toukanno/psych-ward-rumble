#pragma once
// UEを含まない幾何テスト用の最小限の演算。回転はオイラー角から直接評価する。
// 実機での座標変換・描画・UEの浮動小数点実装を検証するものではない。
#include <cmath>
#include <iostream>
#include <algorithm>
#include "CombatRules.h"
struct V {
    double X,Y,Z;
    V(double x=0.,double y=0.,double z=0.):X(x),Y(y),Z(z){}
    V operator+(V a)const{return V(X+a.X,Y+a.Y,Z+a.Z);}
    V operator-(V a)const{return V(X-a.X,Y-a.Y,Z-a.Z);}
    V operator-()const{return V(-X,-Y,-Z);}
    V& operator+=(V a){return *this=*this+a;}
    V operator*(double a)const{return V(X*a,Y*a,Z*a);}
    V operator/(double a)const{return *this*(1./a);}
    V& operator*=(double a){return *this=*this*a;}
    static double DistSquared2D(V a,V b){return (a.X-b.X)*(a.X-b.X)+(a.Y-b.Y)*(a.Y-b.Y);}
    static double Dist2D(V a,V b){return std::sqrt(DistSquared2D(a,b));}
    static double Dist(V a,V b){return (a-b).Size();}
    static double DotProduct(V a,V b){return a.X*b.X+a.Y*b.Y+a.Z*b.Z;}
    double SizeSquared()const{return DotProduct(*this,*this);}
    double Size2D()const{return std::hypot(X,Y);}
    double Size()const{return std::sqrt(X*X+Y*Y+Z*Z);}
    V GetSafeNormal()const{return Size()<1.e-8 ? V() : *this/Size();}
    V GetClampedToMaxSize(double M)const{return Size()<=M ? *this:*this*(M/Size());}
    bool IsNearlyZero()const{return Equals(ZeroVector);}
    bool Equals(V a,double eps=1.e-4)const{
        return std::abs(X-a.X)<=eps&&std::abs(Y-a.Y)<=eps&&std::abs(Z-a.Z)<=eps;
    }
    struct Heading {double Yaw;};
    Heading Rotation()const{return {std::atan2(Y,X)*180./3.14159265358979323846};}
    static const V ZeroVector,OneVector;
};
const V V::ZeroVector;
const V V::OneVector(1,1,1);
constexpr double Degrees=3.14159265358979323846/180.;
struct R{
    double pitch,yaw,roll;
    R(double p=0,double y=0,double r=0):pitch(p*Degrees),yaw(y*Degrees),roll(r*Degrees){}
    V RotateVector(V v)const {
       using std::cos; using std::sin;
       V a(v.X,v.Y*cos(roll)+v.Z*sin(roll),-v.Y*sin(roll)+v.Z*cos(roll));
       V b(a.X*cos(pitch)-a.Z*sin(pitch),a.Y,a.X*sin(pitch)+a.Z*cos(pitch));
       return V(b.X*cos(yaw)-b.Y*sin(yaw),b.X*sin(yaw)+b.Y*cos(yaw),b.Z);
    }
    R Quaternion()const{return *this;}
    V GetAxisZ()const{return RotateVector({0,0,1});}
    bool Equals(R r,double eps)const{
        return std::abs(pitch-r.pitch)<=eps*Degrees && std::abs(yaw-r.yaw)<=eps*Degrees &&
               std::abs(roll-r.roll)<=eps*Degrees;
    }
    static const R ZeroRotator,Identity;
};
const R R::ZeroRotator;
const R R::Identity;
using FQuat=R;
namespace FMath{
    template<class T> T Abs(T a){return std::abs(a);}
    template<class T> T Clamp(T a,T lo,T hi){return std::clamp(a,lo,hi);}
    template<class T> T Sign(T a){return (a>0)-(a<0);}
    template<class T> T Max(T a,T b){return std::max(a,b);}
    template<class T> T Min(T a,T b){return std::min(a,b);}
    template<class T> T Lerp(T a,T b,double t){return a+(b-a)*t;}
    int RoundToInt(double a){return int(std::floor(a+.5));}
    int CeilToInt(double a){return int(std::ceil(a));}
    double Exp(double a){return std::exp(a);}
    double Sin(double a){return std::sin(a);}
    float FInterpTo(float a,float b,float dt,float speed){return std::abs(a-b)<1.e-4f ? b : a+(b-a)*Clamp(dt*speed,0.f,1.f);}
}
#ifdef WARD_BAY_ONLY
struct AWardHUD{
    int RoundArena=0;
    bool WallHit(V,double)const;
    float WallFraction(V,V,double=14)const;
    bool Sight(V,V,double=14)const;
    bool InReach(V,int)const;
    V Constrain(V,V)const;
    V SeparateFighter(V,V,bool)const;
    double KnockScale(V,float,const FQuat&)const;
    V BehindPlayer(V,R,double,float,float&)const;
    bool Test();
};
#endif
