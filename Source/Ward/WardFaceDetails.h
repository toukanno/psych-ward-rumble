#pragma once
#include <array>
#include <cmath>
#include <vector>

// 元の顔のトポロジーを変えず、表面に対応する三角形の重心座標だけを保持する。
// BindPose は X=左右、Y=前方、Z=高さ。描画時の頭部座標では X が前方になる。
namespace WardFaceDetails
{
struct Anchor
{
    int A=-1, B=-1, C=-1;
    double Wa=0., Wb=0., Wc=0.;

    bool Valid() const { return A>=0 && B>=0 && C>=0; }

    template<class Points>
    auto At(const Points &P) const { return P[A]*Wa + P[B]*Wb + P[C]*Wc; }
};

struct Triangle
{
    int A,B,C;
};

// 頭の裏側・眼球・別パーツへ眉を貼り付けないよう、顔本体の最も手前の面を選択。
template<class Points>
Anchor Project(const Points &P, const std::vector<Triangle> &Faces, double X, double Z)
{
    double Best=5.;
    Anchor Result;
    for(const auto &T:Faces)
    {
        const auto &A=P[T.A], &B=P[T.B], &C=P[T.C];
        if((X<A.X && X<B.X && X<C.X) || (X>A.X && X>B.X && X>C.X) ||
           (Z<A.Z && Z<B.Z && Z<C.Z) || (Z>A.Z && Z>B.Z && Z>C.Z))continue;
        double Det=(B.X-A.X)*(C.Z-A.Z)-(C.X-A.X)*(B.Z-A.Z);
        if(std::abs(Det)<1.e-10)continue;
        double Wb=((X-A.X)*(C.Z-A.Z)-(C.X-A.X)*(Z-A.Z))/Det;
        double Wc=((B.X-A.X)*(Z-A.Z)-(X-A.X)*(B.Z-A.Z))/Det;
        double Wa=1.-Wb-Wc;
        if(Wa< -1.e-8 || Wb< -1.e-8 || Wc< -1.e-8)continue;
        double Depth=A.Y*Wa+B.Y*Wb+C.Y*Wc;
        if(Depth>Best)
        {
            Best=Depth;
            Result={T.A,T.B,T.C,Wa,Wb,Wc};
        }
    }
    return Result;
}

struct Vertex
{
    Anchor Upper,Lower;
    double Blend,Offset;
    template<class Points>
    auto At(const Points &P, double Scale) const
    {
        auto Pos=Upper.At(P)*(1.-Blend)+Lower.At(P)*Blend;
        Pos.X+=Offset*Scale;
        return Pos;
    }
};

struct Surface
{
    std::vector<Vertex> Vertices;
    std::vector<int> Indices;

    void Quad(int A,int B,int C,int D)
    {
        // M_Ward は片面。両眉と口内の曲面を両側から検査できるようにする。
        Indices.insert(Indices.end(),{A,B,C,C,B,D,A,C,B,C,D,B});
    }
};

enum Part { Cavity, Enamel, Tongue, Brows, PartCount };
using Plan=std::array<Surface,PartCount>;
constexpr int Strands[]={34,31,39,43,35,32};
constexpr int BrowColor[]={0x45352e,0x493932,0x40322e,0x54423a,0x392f2b,0x493930};

// 評価時には頭部のスキニング後の頂点を参照する。独立した時刻や顎の疑似アニメーションは使わない。
template<class Points>
bool Build(Plan &Out,const Points &P,const std::vector<Triangle> &Faces,int Profile)
{
    if(Profile<0 || Profile>=6)return false;
    auto Lip=[&](double X,double T,double Inset)
    {
        // 中央から口角へ向かって高さを絞り、上唇・下唇の間に奥行きを設ける。
        double U=X/2.25, Width=.57-.24*U*U;
        double Center=153.5+.07*U*U;
        return Vertex{Project(P,Faces,X,Center+Width),Project(P,Faces,X,Center-Width),T,-Inset};
    };
    auto Band=[&](Part Section,double X0,double X1,int Columns,auto Shape)
    {
        auto &S=Out[Section];
        for(int I=0;I<=Columns;++I)
        {
            double U=double(I)/Columns, X=X0+(X1-X0)*U;
            auto Range=Shape(U,X);
            int N=int(S.Vertices.size());
            auto A=Lip(X,Range[0],Range[2]);
            if(!A.Upper.Valid() || !A.Lower.Valid())return false;
            auto B=A;
            B.Blend=Range[1];
            B.Offset=-Range[3];
            S.Vertices.push_back(A);
            S.Vertices.push_back(B);
            if(I>0)S.Quad(N-2,N,N-1,N+1);
        }
        return true;
    };
    // 口の奥、上の前歯6本、下唇に追従する舌。顔本体と歯列データは切り取らない。
    if(!Band(Cavity,-2.24,2.24,22,[](double,double X){
        double Depth=1.02-.07*X*X;
        return std::array<double,4>{.01,.99,Depth,Depth+.08};
    }))return false;
    for(int K=0;K<6;++K)
    {
        double X0=(K-3)*.51+.014;
        if(!Band(Enamel,X0,X0+.482,4,[](double U,double X){
            double Edge=std::abs(U-.5)*2.;
            return std::array<double,4>{.13,.415-.052*Edge*Edge-.018*X*X,
                                        .47+.04*Edge,.425+.055*Edge};
        }))return false;
    }
    if(!Band(Tongue,-1.38,1.38,12,[](double,double X){
        return std::array<double,4>{.66+.075*X*X,.94,.62+.04*X*X,.70};
    }))return false;

    auto &Hair=Out[Brows];
    int Count=Strands[Profile];
    for(int Side:{-1,1})
    {
        int Valid=0;
        for(int K=0;K<Count;++K)
        {
            const double T=(K+.5)/Count;
            const double Arch=std::sin(T*3.14159265358979323846);
            const double Variation=std::sin(2.4*K+Profile*.73+Side*.3);
            const double X=Side*(1.40+3.47*T);
            const double Z=162.46+.38*Arch-.24*T+.10*Variation;
            const double DX=Side*(.08+.25*T), DZ=.22-.25*T+.026*Variation;
            const double W=.014+.008*Arch;
            // 根元・先端を個別に投影し、表情による引っ張りや傾きにも追従させる。
            const auto RootA=Project(P,Faces,X-W*DZ*3,Z+W*DX*3);
            const auto RootB=Project(P,Faces,X+W*DZ*3,Z-W*DX*3);
            const auto Tip=Project(P,Faces,X+DX,Z+DZ);
            if(!RootA.Valid()||!RootB.Valid()||!Tip.Valid())continue;
            int N=int(Hair.Vertices.size());
            Hair.Vertices.push_back({RootA,RootA,0.,.022});
            Hair.Vertices.push_back({RootB,RootB,0.,.022});
            Hair.Vertices.push_back({Tip,Tip,0.,.036});
            Hair.Indices.insert(Hair.Indices.end(),{N,N+1,N+2,N,N+2,N+1});
            ++Valid;
        }
        if(Valid*4<Count*3)return false;
    }
    return true;
}
}
