#include "WardFaceDetails.h"

// 人物QA専用。顔と同じコンポーネントを使い、元のセクション0・1は変更しない。
struct FWardFaceDetails
{
    WardFaceDetails::Plan Plan;
    struct FBuffer
    {
        TArray<V> Points, Normals;
        TArray<int32> Indices;
        TArray<FVector2D> UV;
    };
    FBuffer Buffers[WardFaceDetails::PartCount];

    static void Attach(FContender &F, const TArray<int32> &Indices)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("WardVisualQA")) ||
           !FParse::Param(FCommandLine::Get(),TEXT("WardFaceDetails")))return;
        auto Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/M_Ward.M_Ward"));
        if(!Material || !F.Skin || F.BindPose.Num()!=F.BindIndices.Num())return;
        std::vector<WardFaceDetails::Triangle> Faces;
        for(int I=0;I+2<Indices.Num();I+=3)
        {
            int A=Indices[I], B=Indices[I+1], C=Indices[I+2];
            if(!F.BindPose.IsValidIndex(A)||!F.BindPose.IsValidIndex(B)||!F.BindPose.IsValidIndex(C))return;
            // 元データで表情補正を持つ本体5999頂点に限定。口や眉と無関係な領域も除外。
            if(F.BindIndices[A]>=5999 || F.BindIndices[B]>=5999 || F.BindIndices[C]>=5999)continue;
            const V &P=F.BindPose[A], &Q=F.BindPose[B], &S=F.BindPose[C];
            if(FMath::Max3(P.Y,Q.Y,S.Y)<=5. || FMath::Max3(P.Z,Q.Z,S.Z)<152. ||
               FMath::Min3(P.Z,Q.Z,S.Z)>164.)continue;
            Faces.push_back({A,B,C});
        }
        auto Details=MakeShared<FWardFaceDetails>();
        if(!WardFaceDetails::Build(Details->Plan,F.BindPose,Faces,F.Portrait))return;
        const int Colors[]={0x371c25,0xbba991,0x984e56,WardFaceDetails::BrowColor[F.Portrait]};
        for(int K=0;K<WardFaceDetails::PartCount;++K)
        {
            auto &Buffer=Details->Buffers[K];
            const auto &Part=Details->Plan[K];
            for(const auto &Vertex:Part.Vertices)
            {
                V Pos=Vertex.At(F.Neutral,F.FaceScale);
                Buffer.Points.Add(Pos);
                Buffer.Normals.Add(V(1.,Pos.Y*.075,0.).GetSafeNormal());
                Buffer.UV.Add(FVector2D(0.,0.));
            }
            for(int I:Part.Indices)Buffer.Indices.Add(I);
            auto Paint=UMaterialInstanceDynamic::Create(Material,F.Skin);
            if(!Paint)return;
            Paint->SetVectorParameterValue(TEXT("Paint"),Pig(Colors[K]));
            Paint->SetScalarParameterValue(TEXT("Finish"),K==WardFaceDetails::Enamel?.36f:.69f);
            F.Skin->CreateMeshSection_LinearColor(K+2,Buffer.Points,Buffer.Indices,Buffer.Normals,Buffer.UV,
                                                  {},TArray<FProcMeshTangent>(),false,false);
            F.Skin->SetMaterial(K+2,Paint);
        }
        F.FaceDetails=Details;
    }

    void Update(FContender &F,const TArray<V> &Pose)
    {
        for(int K=0;K<WardFaceDetails::PartCount;++K)
        {
            auto &Buffer=Buffers[K];
            for(int I=0;I<Buffer.Points.Num();++I)
                Buffer.Points[I]=Plan[K].Vertices[I].At(Pose,F.FaceScale);
            F.Skin->UpdateMeshSection_LinearColor(K+2,Buffer.Points,Buffer.Normals,Buffer.UV,{}, {},false);
        }
    }
};
