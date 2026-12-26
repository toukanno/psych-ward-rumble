#pragma once
#include <cmath>
#include <vector>

namespace WardTest
{
// ゲームと同じUV・巻き順・前身頃の寸法で、描画APIを使わずに分割処理を検証する。
template<class T> struct Array : std::vector<T>
{
    void Reserve(int n){this->reserve(n);}
    int Num() const{return static_cast<int>(this->size());}
    int Add(T v){this->push_back(v);return Num()-1;}
};
struct V
{
    double X,Y,Z;
    V operator-(V b)const{return {X-b.X,Y-b.Y,Z-b.Z};}
    V operator+(V b)const{return {X+b.X,Y+b.Y,Z+b.Z};}
    V operator*(double k)const{return {X*k,Y*k,Z*k};}
    double norm()const{return std::sqrt(X*X+Y*Y+Z*Z);}
    V GetSafeNormal()const{return *this*(1./norm());}
};
struct Surface
{
    Array<V> Vertices,Normals,UV;
    Array<float> Tint;
    Array<int> Indices;
};
}
