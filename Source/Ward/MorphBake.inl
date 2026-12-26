#include "Serialization/MemoryWriter.h"
bool AWardMode::BakeExpressions(int32 Style)
{
#if WITH_EDITOR
    const FString Source = Style < 0 ? TEXT("/Game/Real/WardDNA.WardDNA") :
        FString::Printf(TEXT("/Game/Real/WardCast%d_Head.WardCast%d_Head"),Style,Style);
    auto DNA=LoadObject<UDNA>(nullptr,*Source);
    if(!DNA)return false;
    auto Reader=DNA->GetDNAReader();
    if(!Reader)return false;
    TArray<uint8> Data;
    FMemoryWriter Out(Data);
    int32 Layers=2;
    Out<<Layers;
    for(int LOD : {0,2}){
        auto List=Reader->GetMeshIndicesForLOD(LOD);
        if(List.IsEmpty())return false;
        int M=List[0];
        for(int Candidate:List)
            if(Reader->GetVertexPositionCount(Candidate)>Reader->GetVertexPositionCount(M))M=Candidate;
        int32 N=Reader->GetVertexPositionCount(M),T=Style<0?0:Reader->GetBlendShapeTargetCount(M);
        UE_LOG(LogTemp,Display,TEXT("Ward Bake %d LOD %d mesh %s verts %d targets %d"),Style,LOD,*Reader->GetMeshName(M),N,T);
        if(!N)return false;
        Out<<N<<T;
        for(int i=0;i<N;i++){
            FVector3f P(Reader->GetVertexPosition(M,i));
            Out<<P;
        }
        for(int j=0;j<T;j++){
            auto Ids=Reader->GetBlendShapeTargetVertexIndices(M,j);
            int32 Channel=Reader->GetBlendShapeChannelIndex(M,j),Count=Ids.Num();
            Out<<Channel<<Count;
            for(int k=0;k<Count;k++){
                int32 Id=Ids[k]; FVector3f Delta(Reader->GetBlendShapeTargetDelta(M,j,k));
                Out<<Id<<Delta;
            }
        }
    }
    return FFileHelper::SaveArrayToFile(Data,*(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Expression%d.bin"),Style)));
#else
    return false;
#endif
}
