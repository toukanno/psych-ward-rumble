// The ward has a level floor at Z = 0. Measurements use the shoe meshes
// themselves, including heel/toe roll, instead of a fixed offset from a knee.
static double SoleZ(const FContender& Actor,int Side)
{
    double Min=DBL_MAX;
    for(auto* Shoe:Actor.Shoes[Side]){
        if(!Shoe)continue;
        const auto* Section=Shoe->GetProcMeshSection(0);
        if(!Section)continue;
        const FTransform& Transform=Shoe->GetComponentTransform();
        for(const auto& Vertex:Section->ProcVertexBuffer)
            Min=FMath::Min(Min,Transform.TransformPosition(Vertex.Position).Z);
    }
    return Min;
}

static void FitLeg(FContender& Actor,int K,V Goal,FQuat SoleRotation,FQuat Basis)
{
    const V Hip=Actor.Legs[K]->GetComponentLocation();
    const V Upper=Actor.Knees[K]->GetRelativeLocation(),Lower=Actor.Ankles[K]->GetRelativeLocation();
    const double A=Upper.Size(), B=Lower.Size();
    const V Axis=(Goal-Hip).GetSafeNormal();
    const double Distance=FMath::Clamp(V::Distance(Hip,Goal),FMath::Abs(A-B)+.01,A+B-.001);
    const double Along=(A*A-B*B+Distance*Distance)/(2.*Distance);
    const double Out=FMath::Sqrt(FMath::Max(0.,A*A-Along*Along));
    const V Forward=Basis.RotateVector(V::ForwardVector);
    const V Bend=V::VectorPlaneProject(Forward,Axis).GetSafeNormal();
    const V Knee=Hip+Axis*Along+Bend*Out;
    const auto AimSegment=[&](V Rest,V Wanted){
        return FQuat::FindBetweenNormals(Basis.RotateVector(Rest.GetSafeNormal()),Wanted.GetSafeNormal())*Basis;
    };
    Actor.Legs[K]->SetWorldRotation(AimSegment(Upper,Knee-Hip));
    Actor.Knees[K]->SetWorldRotation(AimSegment(Lower,Goal-Knee));
    Actor.Ankles[K]->SetWorldRotation(SoleRotation);
}

static void PlaceFeet(FContender& Actor,const R& Rotation,V Travel,float Dt,double Bob)
{
    const FQuat Basis=R(0,Rotation.Yaw,0).Quaternion();
    const V Right=Basis.RotateVector(V::RightVector);
    const V Move=Travel.GetSafeNormal2D();
    const double Lateral=V::DotProduct(Right,Move);
    const double Height=Actor.AvatarScale;
    const double Dist=Travel.Size2D();
    const double Speed=Dist/FMath::Max(Dt,.0001f);
    const double Length=Actor.CycleLength;
    const double Weight=FMath::SmoothStep(2.,72.,Speed);
    if(Actor.Grounded && Weight>.05 && V::DotProduct(Actor.LastTravel,Move)<-.7){
        const int K=Actor.SupportFoot;
        const V Stand=Actor.P+Right*((K?-1.:1.)*Height*87.);
        const double Phase=FMath::Clamp(.25-V::DotProduct(Actor.FootLock[K]-Stand,Move)/Length,.015,.48);
        Actor.Step=FMath::Frac(Phase+K*.5);
    }
    V Target[2];
    FQuat ShoeRotation[2];
    double Pelvis=FMath::Min(.0,Bob)-.85*Actor.Blend;
    // A stop is two short steps. Land the swing foot before moving the
    // load-bearing foot so that neither shoe is dragged along the ground.
    const bool IdleNow=Weight<=.05;
    if(!Actor.Grounded)Actor.SettleTime=.34;
    else if(IdleNow && !Actor.LastTravel.IsNearlyZero() && Actor.SettleTime<=0.){
        Actor.StopSupport=Actor.SupportFoot;
        for(int K=0;K<2;++K)Actor.StopOrigin[K]=Actor.FootLock[K];
    }
    Actor.SettleTime=IdleNow?FMath::Min(.34,Actor.SettleTime+Dt):0.;
    int Stance=0;
    for(int K=0;K<2;K++){
        const double Side=K?-1.:1.;
        const double Phase=FMath::Frac(double(Actor.Step)+K*.5);
        const double Swing=FMath::Clamp(2.*Phase-1.,0.,1.);
        const double Air=FMath::Square(FMath::Sin(PI*Swing))*Weight;
        double Rise=Air*(6.2+7.3*Actor.RunWeight);
        const V Idle=Actor.P+Right*(Side*Height*87.);
        const double Offset=Phase<.5?.25-Phase:FMath::SmoothStep(0.,1.,Swing)*.5-.25;
        V Desired=Idle+Move*(Offset*Length*Weight);
        const bool Plant=Phase<.5 && Weight>.05;
        const double FacingDelta=V::DotProduct(Actor.LastTravel,Move);
        const bool LargeTurn=FacingDelta<.35&&FacingDelta>=-.7;
        if(Plant && Actor.InContact[K] && !LargeTurn
             && V::Dist2D(Actor.FootLock[K],Idle)<Height*415.)
            Desired=Actor.FootLock[K];
        else if(IdleNow && Actor.Grounded && Actor.SettleTime<.34){
            const double T=FMath::Clamp(Actor.SettleTime/.17-(K==Actor.StopSupport?1.:0.),0.,1.);
            const V Origin=Actor.StopOrigin[K];
            Desired=FMath::Lerp(Origin,Idle,FMath::SmoothStep(0.,1.,T));
            Rise=FMath::Min(4.,V::Dist2D(Origin,Idle)*.22)*FMath::Sin(PI*T);
        }
        // When a new stride begins, take off from the last world-space
        // contact, even if the character changed speed mid-step.
        if(Plant)Stance=K;
        if(!Actor.Grounded||LargeTurn||Plant||Weight<=.05)Actor.LiftOffset[K]=V::ZeroVector;
        else if(Actor.InContact[K])Actor.LiftOffset[K]=Actor.FootLock[K]-Desired;
        if(!Plant)Desired+=Actor.LiftOffset[K]*(1.-FMath::SmoothStep(0.,.68,Swing));
        // Keep the feet on their own sides even during a strafe or a pivot.
        double Margin=Side*V::DotProduct(Desired-Actor.P,Right);
        if(Margin<6.2)Desired+=Right*(Side*(6.2-Margin));
        Desired.Z=0;
        Actor.FootLock[K]=Desired;
        Actor.InContact[K]=Plant;
        const double Roll=Air*FMath::Cos(Swing*PI)*-19.*(1.-FMath::Abs(Lateral));
        ShoeRotation[K]=Basis*R(Roll,Side*3.,0).Quaternion();
        double Bottom=DBL_MAX;
        for(const V& Point:Actor.SoleHull[K])
            Bottom=FMath::Min(Bottom,ShoeRotation[K].RotateVector(Point).Z);
        if(Bottom==DBL_MAX)Bottom=-81.*Height;
        Target[K]=Desired+V(0,0,Rise-Bottom);
        const V Anchor=Rotation.RotateVector(Actor.Legs[K]->GetRelativeLocation());
        const double Reach=Actor.Knees[K]->GetRelativeLocation().Size()
                          +Actor.Ankles[K]->GetRelativeLocation().Size()-.02;
        const double Flat=V::DistSquared2D(Actor.P+Anchor,Target[K]);
        Pelvis=FMath::Min(Pelvis,Target[K].Z+FMath::Sqrt(FMath::Max(0.,Reach*Reach-Flat))-Anchor.Z);
    }
    Actor.Body->SetActorLocationAndRotation(Actor.P+V(0,0,Pelvis),Rotation);
    for(int K=0;K<2;K++)FitLeg(Actor,K,Target[K],ShoeRotation[K],Basis);
    Actor.LastTravel=Move;
    Actor.SupportFoot=Stance;
    Actor.Grounded=true;
}
