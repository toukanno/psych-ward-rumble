#include "WardSecondary.h"

// -WardSecondaryMotion を指定したキャラクターだけがこの状態を保持する。
// 頭と首・顔・Groom 本体には触れず、頭に追従する細い補助毛束の先端を動かす。
struct FWardSecondary
{
    WardSecondary::Motion Motion;
    UProceduralMeshComponent *Tips=nullptr;
    TArray<FVector> Rest, Delta, Current, Normals;
    TArray<FVector2D> UV;
    double LastSleeve=0., LastLeg=0., LastHair=0.;

    template<class THeadSource>
    void BuildHair(FContender &F,const THeadSource &Source)
    {
        if(Tips || !F.Head || !F.Body || Source.Faces.IsEmpty())return;
        auto BaseMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/M_Ward.M_Ward"));
        if(!BaseMaterial)return;
        const int Style=F.Portrait;
        if(Style<0 || Style>=6)return;
        TArray<int32> Indices;
        FRandomStream Rand(13270+Style);
        const double Width=Style==3?1.11:(Style==1||Style==5)?.96:1.02;
        const double Height=Style==3?.98:Style==4?1.065:1.;
        const double Lift=Style==3?.2:Style==4?1.48:.84;
        constexpr int Sides=4, Segments=7, MaxStrands=96;
        int Strands=0;
        // WardHair.inl と同じ頭部変換。側面と後頭部だけに生成し、顔・眉を避ける。
        // 三角形の重心付近に散らす。頂点の番号はアセット間で仮定しない。
        for(int Attempt=0;Attempt<MaxStrands*48 && Strands<MaxStrands;++Attempt)
        {
            const auto T=Source.Faces[Rand.RandRange(0,Source.Faces.Num()-1)];
            if(T.X>=5999 || T.Y>=5999 || T.Z>=5999)continue;
            const FVector A=Source.Positions[T.X], B=Source.Positions[T.Y], C=Source.Positions[T.Z];
            double U=Rand.FRand(), W=Rand.FRand();
            if(U+W>1.){U=1.-U;W=1.-W;}
            const FVector Q=A+(B-A)*U+(C-A)*W;
            if(Q.Y>1.8 || Q.Z<157. || (Style==3 && Q.Z>166.8))continue;
            const double Line=155.+11.8*FMath::SmoothStep(-3.,7.4,Q.Y)+(Style==2?1.1:0.);
            if(Q.Z<Line+.55 || (Q.Z<161.8 && Q.Y>0.))continue;
            const double H=FMath::Clamp((Q.Z-158.)/7.,0.,1.);
            const double S=FMath::Clamp(Q.X,-6.2,6.2);
            const FVector Root((Q.Y-2.7)*(1.+H*.07),(S+.63*(Q.X-S))*Width*(1.+H*Lift*.09)*.97,
                               (Q.Z-147.)*Height+H*Lift+.63);
            const FVector N=FVector(Root.X+2.2,Root.Y*1.38,(Root.Z-13.)*.86).GetSafeNormal();
            FVector Dir(-.8,Root.Y>.5?1.:-1.,-1.4);
            if(Style==1) Dir=FVector(-2.,-Root.Y*.12,-.6);
            if(Style==5) Dir=FVector(-.58,Root.Y>-1.3?1.:-1.,-2.7);
            if(Style==4) Dir.X=.1;
            const FVector Along=FVector::VectorPlaneProject(Dir,N).GetSafeNormal();
            const FVector Across=FVector::CrossProduct(Along,N).GetSafeNormal();
            if(N.IsNearlyZero() || Along.IsNearlyZero() || Across.IsNearlyZero())continue;
            const double Length=Rand.FRandRange(.84f,1.10f)*(Style==3?1.4:Style==4?3.8:3.);
            const double Rise=Rand.FRandRange(.39f,.64f)*(Style==3?.43:Style==4?1.28:.83);
            const double Wave=Rand.FRandRange(-.12f,.12f);
            const double Drape=Style==5?FMath::SmoothStep(2.,6.,FMath::Abs(Root.Y))*
                                          (1.-FMath::SmoothStep(1.,6.,Root.X)):0.;
            const double Side=Root.Y>-1.3?1.:-1.;
            const FVector Swing=FVector::VectorPlaneProject(FVector(-.70,Side*.32,.15),N).GetSafeNormal();
            for(int K=0;K<=Segments;++K)
            {
                const double Taper=double(K)/Segments, Distance=Length*Taper;
                FVector Center=Root+Along*Distance+N*(-.09+Rise*FMath::Sin(Taper*2.62)-Distance*Distance*.054)+
                               Across*(Wave*FMath::Sin(4.*Taper));
                if(Style==5)
                    Center+=FVector(-1.3*Taper,Side*(1.75*Taper-1.4*Taper*Taper*Taper),-9.8*Taper*Taper*Drape);
                const double Radius=.021*(1.-.90*Taper*Taper);
                const int First=Rest.Num();
                for(int J=0;J<Sides;++J)
                {
                    const double Angle=2.*PI*J/Sides;
                    const FVector Normal=N*FMath::Cos(Angle)+Across*FMath::Sin(Angle);
                    Rest.Add(Center+Normal*Radius);
                    Delta.Add(Swing*WardSecondary::TipAmount(Taper,Style));
                    Normals.Add(Normal);
                    UV.Add(FVector2D(double(J)/Sides,Taper));
                    if(K)
                    {
                        const int I=First+J, Next=First+(J+1)%Sides;
                        Indices.Append({I-Sides,Next-Sides,I,I,Next-Sides,Next});
                    }
                }
            }
            ++Strands;
        }
        if(!Strands)return;
        Current=Rest;
        Tips=NewObject<UProceduralMeshComponent>(F.Body);
        Tips->SetupAttachment(F.Head);
        Tips->SetRelativeScale3D(FVector(F.BodyScale/.145));
        Tips->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Tips->SetCastShadow(false);
        Tips->CreateMeshSection_LinearColor(0,Rest,Indices,Normals,UV,TArray<FLinearColor>(),TArray<FProcMeshTangent>(),false,false);
        auto Material=UMaterialInstanceDynamic::Create(BaseMaterial,Tips);
        constexpr float Levels[]={.022f,.012f,.083f,.135f,.017f,.058f};
        const float Level=Levels[Style];
        Material->SetVectorParameterValue(TEXT("Paint"),FLinearColor(Level,Level*.81f,Level*.72f));
        Material->SetVectorParameterValue(TEXT("Glow"),FLinearColor::Black);
        Material->SetScalarParameterValue(TEXT("Steel"),0.f);
        Material->SetScalarParameterValue(TEXT("Finish"),.50f);
        Tips->SetMaterial(0,Material);
        Tips->RegisterComponent();
    }

    void Skin(FContender &F,double Dt,double Speed)
    {
        Motion.Advance(Dt,Speed,F.Walk,F.Impact);
        auto Apply=[&](TArray<FContender::FArmSurface> &Parts,USceneComponent **Joints,bool Leg,
                        double Amount,double &Previous)
        {
            const bool Changed=Amount!=Previous;
            Previous=Amount;
            for(auto &Arm:Parts)
            {
                const FQuat Bend=Joints[Arm.Side]->GetRelativeRotation().Quaternion();
                if(!Changed && Arm.HasBend && Arm.LastBend.Equals(Bend,.0001f))continue;
                Arm.LastBend=Bend;
                Arm.HasBend=true;
                for(int I=0;I<Arm.Rest.Num();++I)
                {
                    const float W=Arm.Weights[I];
                    if(W<=0 && (Leg || F.Job!=1))continue;
                    auto Q=W>=1?Bend:FQuat::Slerp(FQuat::Identity,Bend,W);
                    FVector P=Arm.Rest[I]-Arm.Pivot, Normal=Arm.Normal[I];
                    const auto Shift=WardSecondary::Cloth(-P.Z,F.BodyScale,Leg,Arm.Side,Amount,F.Job);
                    P.X+=Shift.Offset;
                    // X'=X+f(-Z) の逆転置。袖の陰影が膝・肘の変形に追従する。
                    Normal.Z+=Shift.Slope*Normal.X;
                    Arm.Current[I]=Arm.Pivot+Q.RotateVector(P);
                    Arm.Directions[I]=Q.RotateVector(Normal.GetSafeNormal());
                }
                Arm.Mesh->UpdateMeshSection_LinearColor(0,Arm.Current,Arm.Directions,Arm.UV,{},{},false);
            }
        };
        Apply(F.Sleeves,F.Elbows,false,Motion.Sleeve.Position,LastSleeve);
        Apply(F.TrouserLegs,F.Knees,true,Motion.Trouser.Position,LastLeg);
        if(Tips && LastHair!=Motion.Hair.Position)
        {
            LastHair=Motion.Hair.Position;
            for(int I=0;I<Rest.Num();++I)Current[I]=Rest[I]+Delta[I]*LastHair;
            Tips->UpdateMeshSection_LinearColor(0,Current,Normals,UV,{},{},false);
        }
    }
};
