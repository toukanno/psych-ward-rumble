#include "../Source/Ward/WardFaceDetails.h"
#include <cassert>
#include <cmath>

namespace
{
struct Point
{
    double X,Y,Z;
    Point operator*(double A) const { return {X*A,Y*A,Z*A}; }
    Point operator+(const Point &B) const { return {X+B.X,Y+B.Y,Z+B.Z}; }
};

bool Near(double A,double B) {return std::abs(A-B)<1.e-8;}
}

int main()
{
    using namespace WardFaceDetails;
    // テスト用の簡易平面。投影先の前後が重なっていても手前の三角形のみを選ぶ。
    std::vector<Point> Bind,Pose;
    std::vector<Triangle> Faces;
    for(double Depth:{6.,9.})
    {
        for(double Z:{152.,153.,154.,155.,161.,164.})
        {
            for(double X:{-7.,7.})
            {
                Bind.push_back({X,Depth,Z});
                Pose.push_back({Depth-2.7,X,Z-147.});
            }
            int N=int(Bind.size());
            if(Z>152.)
            {
                Faces.push_back({N-4,N-3,N-2});
                Faces.push_back({N-3,N-1,N-2});
            }
        }
    }
    Faces.push_back({0,1,1});
    auto Hit=Project(Bind,Faces,-1.3,153.5);
    assert(Hit.Valid() && Near(Hit.At(Bind).Y,9.) && Near(Hit.At(Bind).X,-1.3));
    assert(!Project(Bind,Faces,9.,153.).Valid());
    Plan Invalid;
    assert(!Build(Invalid,Bind,Faces,6));
    assert(!Build(Invalid,Bind,{},0));
    auto Animated=Pose;
    // 眉のみを上げ、下唇を下げる。口の各層が異なる重みで追従することを確認。
    for(int I=0;I<int(Animated.size());++I)
    {
        if(Bind[I].Z>=161.)Animated[I].Z+=.25;
        if(Bind[I].Z<=153.)Animated[I].Z-=.65;
    }
    for(int Profile=0;Profile<6;++Profile)
    {
        Plan Details;
        assert(Build(Details,Bind,Faces,Profile));
        assert(int(Details[Brows].Vertices.size())==Strands[Profile]*6);
        double JawDelta[PartCount]{};
        for(int K=0;K<PartCount;++K)
        {
            const auto &S=Details[K];
            assert(!S.Vertices.empty() && !S.Indices.empty() && S.Indices.size()%3==0);
            for(int Index:S.Indices)assert(Index>=0 && Index<int(S.Vertices.size()));
            for(const auto &Vertex:S.Vertices)
            {
                auto Rest=Vertex.At(Pose,1.);
                auto Posed=Vertex.At(Animated,1.);
                assert(std::isfinite(Posed.X)&&std::isfinite(Posed.Y)&&std::isfinite(Posed.Z));
                if(K==Brows)
                {
                    assert(Rest.X>6.3 && Rest.X<6.35);
                    assert(Near(Posed.Z-Rest.Z,.25));
                }
                else
                {
                    assert(Rest.X<6.0 && Rest.X>5.);
                    assert(Posed.Z<=Rest.Z);
                    JawDelta[K]+=Rest.Z-Posed.Z;
                }
            }
            JawDelta[K]/=double(S.Vertices.size());
        }
        assert(JawDelta[Enamel]<JawDelta[Cavity]);
        assert(JawDelta[Cavity]<JawDelta[Tongue]);
    }
}
