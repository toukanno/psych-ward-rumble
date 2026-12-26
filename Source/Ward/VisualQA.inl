// Inspect the actual procedural mesh section after posing, in world space.
namespace
{
bool MeasureRenderedSeam(const FContender &P, double &MaxGap, double &MinDot, int &Samples)
{
    MaxGap=0; MinDot=1; Samples=0;
    if (!P.Skin || P.TorsoRimMeshes.Num()!=2)
        return false;
    auto Face=P.Skin->GetProcMeshSection(0);
    if (!Face || !Face->bSectionVisible || !P.Skin->GetMaterial(0) ||
        Face->ProcVertexBuffer.Num()!=P.FaceRimSlots.Num())
        return false;
    // 通常の撮影では表情更新後も横顔・襟・歯の情報が残っていることを検査。
    // 眼球は別セクションで、顔の三角形から参照されない頂点は検査対象外。
    if (P.ProfileUV)
    {
        const int32 Count=Face->ProcVertexBuffer.Num();
        if (P.CollarUV.Num()!=Count || P.DetailUV.Num()!=Count || P.FaceMasks.Num()!=Count)
            return false;
        bool SawProfile=false, SawCenter=false;
        for (uint32 Index : Face->ProcIndexBuffer)
        {
            if (Index>=uint32(Count))return false;
            const auto &Point=Face->ProcVertexBuffer[Index];
            const auto &Side=Point.UV2;
            if (Point.UV1.ContainsNaN() || Side.ContainsNaN() || Point.UV3.ContainsNaN() ||
                (Point.UV1-P.CollarUV[Index]).Size()>.00001 ||
                (Side-P.DetailUV[Index]).Size()>.00001 ||
                (Point.UV3-P.FaceMasks[Index]).Size()>.00001 ||
                Point.UV3.Y<0. || Point.UV3.Y>1. || Side.X<.60 || Side.X>.85 || Side.Y<0. || Side.Y>1.)
                return false;
            SawProfile|=Point.UV3.Y>.9;
            SawCenter|=Point.UV3.Y<.1;
        }
        if (!SawProfile || !SawCenter)return false;
    }
    TSet<int> Seen;
    for (int I=0; I<Face->ProcVertexBuffer.Num(); ++I)
    {
        int Slot=P.FaceRimSlots[I];
        if (Slot<0) continue;
        if (Slot>=50) return false;
        int Half=Slot/25, Col=Slot%25;
        auto Mesh=P.TorsoRimMeshes[Half];
        auto Torso=Mesh ? Mesh->GetProcMeshSection(0) : nullptr;
        if (!Torso || !Torso->bSectionVisible || !Mesh->GetMaterial(0) || Torso->ProcVertexBuffer.Num()<26) return false;
        const auto &F=Face->ProcVertexBuffer[I];
        const auto &B=Torso->ProcVertexBuffer[Col];
        V FacePos=P.Skin->GetComponentTransform().TransformPosition(F.Position);
        V BodyPos=Mesh->GetComponentTransform().TransformPosition(B.Position);
        V FaceN=P.Skin->GetComponentTransform().TransformVectorNoScale(F.Normal).GetSafeNormal();
        V BodyN=Mesh->GetComponentTransform().TransformVectorNoScale(B.Normal).GetSafeNormal();
        if (FacePos.ContainsNaN() || BodyPos.ContainsNaN() || FaceN.ContainsNaN() || BodyN.ContainsNaN())
            return false;
        MaxGap=FMath::Max(MaxGap,V::Dist(FacePos,BodyPos));
        MinDot=FMath::Min(MinDot,V::DotProduct(FaceN,BodyN));
        Seen.Add(Slot);
        ++Samples;
    }
    return Seen.Num()==50 && Samples>=50;
}
}
// A real rendered QA turntable, invoked only with -WardVisualQA.
// Captures 6 portraits x 3 uniforms x 12 viewpoints without altering normal play.
void AWardHUD::DrawVisualQA()
{
    constexpr int Views = 12, FramesPerView = 12, Total = 6 * 3 * Views;
    static int Frame = 0;
    static FString SeamReport=TEXT("Portrait,Uniform,View,MaxGapCm,MinNormalDot,Samples,Valid\n");
    int Case = Frame / FramesPerView, Within = Frame % FramesPerView;
    if (Case >= Total)
    {
        FFileHelper::SaveStringToFile(SeamReport, *(FPaths::ProjectSavedDir()/TEXT("VisualSeam.csv")));
        FFileHelper::SaveStringToFile(TEXT("216\n"), *(FPaths::ProjectSavedDir() / TEXT("VisualQAComplete.txt")));
        FPlatformMisc::RequestExit(false);
        return;
    }
    int Portrait = Case / (3 * Views), Job = Case / Views % 3, View = Case % Views;
    Test = true;
    CaptureOff = true;
    if (Within == 0)
    {
        if (View == 0)
            Make(0, Job, Portrait);
        for (int I = 1; I < 6; ++I)
            if (People[I].Body)
                People[I].Body->SetActorHiddenInGame(true);
        Dividers->SetActorHiddenInGame(true);
        Curtain->SetActorHiddenInGame(true);
        Ceiling->SetActorHiddenInGame(true);
        auto &P = People[0];
        P.P = V::ZeroVector;
        P.Walk = .21f;
        P.Blend = 0.f;
        P.Impact = 0.f;
        for (int I = 0; I < 2; ++I)
        {
            P.Legs[I]->SetRelativeRotation(R::ZeroRotator);
            P.Knees[I]->SetRelativeRotation(R::ZeroRotator);
            P.Arms[I]->SetRelativeRotation(R(0, 0, I ? -6. : 6.));
            P.Elbows[I]->SetRelativeRotation(R(6, 0, 0));
        }
        // 歩行や走行の揺れが次の比較用カットに持ち越されないようにする。
        P.Secondary = {};
        P.Attention = {};
        if (P.GroomRoot) P.GroomRoot->SetRelativeLocationAndRotation(V::ZeroVector, R::ZeroRotator);
        P.SkinArms();
        P.Body->SetActorLocationAndRotation(P.P, R::ZeroRotator);
        if (FParse::Param(FCommandLine::Get(),TEXT("WardSkinSSSPreview")) && !P.SkinPreviewReady)
        {
            FFileHelper::SaveStringToFile(TEXT("Missing SSS preview material"),*(FPaths::ProjectSavedDir()/TEXT("VisualQAError.txt")));
            FPlatformMisc::RequestExit(false);
            return;
        }
        if (FParse::Param(FCommandLine::Get(),TEXT("WardFaceStudy")) && !P.StudyReady)
        {
            FFileHelper::SaveStringToFile(TEXT("No usable brow or mouth study region"),*(FPaths::ProjectSavedDir()/TEXT("VisualQAError.txt")));
            FPlatformMisc::RequestExit(false);
            return;
        }
        if (!P.ProfileUV)
        {
            const FString Error=FString::Printf(
                TEXT("Missing three-view portrait or material: portrait=%d uniform=%d"),Portrait,Job);
            FFileHelper::SaveStringToFile(Error,*(FPaths::ProjectSavedDir()/TEXT("VisualQAError.txt")));
            FPlatformMisc::RequestExit(false);
            return;
        }
        if (!P.Skin || !P.PortraitReady)
        {
            const FString Error = FString::Printf(
                TEXT("Missing portrait mesh, face material, collar, eyes or groom: portrait=%d uniform=%d"), Portrait, Job);
            FFileHelper::SaveStringToFile(Error, *(FPaths::ProjectSavedDir() / TEXT("VisualQAError.txt")));
            FPlatformMisc::RequestExit(false);
            return;
        }
    }
    // 静止画は全員が開眼する同じ時刻に固定し、頭の向きはカメラだけで比較する。
    const bool Still = View <= 6 || View >= 10;
    Time = Still ? 1.9f : Time + 1.f / 60;
    auto &P = People[0];
    if (View == 7 || View == 8)
    {
        P.Blend = 1.f;
        ApplyMotion(P, 0, View == 7 ? 165. : 435., 1.f / 60, V(1, 0, 0));
    }
    if (View == 9)
        P.Impact = .19f;
    const R NeutralHead = R::ZeroRotator;
    AnimateFace(0, Still ? &NeutralHead : nullptr);
    // 従来の撮影番号を維持し、末尾の2方向で頬から耳、顎から襟へのつながりを見る。
    constexpr double Yaws[] = {0., 90., 180., 270., 0., 0., 0., 45., -45., 0., 45., -45.};
    static_assert(UE_ARRAY_COUNT(Yaws) == Views);
    const double Yaw = Yaws[View];
    double Elevation = View == 4 ? 27. : View == 5 ? -22. : 0.;
    bool Whole = View >= 6 && View <= 8;
    // 長身の人物でも髪の先まで入るように、首から上の寸法に合わせる。
    const double Scale = P.BodyScale / .145;
    V Aim = Whole ? P.Body->GetActorLocation() + V(0, 0, 88) : P.Head->GetComponentLocation() + V(0, 0, 8.5 * Scale);
    V Eye = Aim + R(Elevation, Yaw, 0).RotateVector(V(Whole ? 440. : 112. * Scale, 0, 0));
    Cam->GetCameraComponent()->SetFieldOfView(Whole ? 47.f : 42.f);
    Cam->SetActorLocationAndRotation(Eye, (Aim - Eye).Rotation());
    if (Within == FramesPerView - 4)
    {
        double Gap, Dot;
        int Samples;
        bool Valid=MeasureRenderedSeam(P,Gap,Dot,Samples);
        SeamReport+=FString::Printf(TEXT("%d,%d,%d,%.8f,%.8f,%d,%d\n"),Portrait,Job,View,Gap,Dot,Samples,int(Valid));
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Neck_P%02d_J%d_V%02d.png"), Portrait, Job, View), false, false);
    }
    ++Frame;
}

// Environment comparisons are kept separate from the neck turntable. All variants share camera positions.
void AWardHUD::DrawEnvironmentQA()
{
    constexpr int Variants=7, Views=4, FramesPerCase=24;
    static int Frame=0;
    int Case=Frame/FramesPerCase, Within=Frame%FramesPerCase;
    if (Case>=Variants*Views)
    {
        FFileHelper::SaveStringToFile(TEXT("28\n"),*(FPaths::ProjectSavedDir()/TEXT("EnvironmentQAComplete.txt")));
        FPlatformMisc::RequestExit(false);
        return;
    }
    int Variant=Case/Views, View=Case%Views;
    Test=true; CaptureOff=true; Mode=1; ShoulderView=true;
    if (Within==0)
    {
        Options[20] = Variant<=3 ? Variant : Variant==5 ? 3 : 0;
        Options[21] = Variant==5;
        Options[22] = Variant==4 || Variant==6;
        Options[23] = Variant==4 || Variant==6;
        Options[19] = Variant==6;
        Preferences(true); // Tests never write player settings.
        People[0].P=V(250,0,0);
        People[0].Body->SetActorLocationAndRotation(People[0].P,R(0,180,0));
        for (int I=1;I<6;++I)
            if (People[I].Body) People[I].Body->SetActorHiddenInGame(true);
        Dividers->SetActorHiddenInGame(false);
        Dividers->SetActorScale3D(V::OneVector);
        Ceiling->SetActorHiddenInGame(false);
        Curtain->SetActorHiddenInGame(true);
    }
    Time+=1.f/60;
    const V Eyes[]={V(110,0,151),V(-160,-600,220),V(100,0,230),V(-520,0,162)};
    const V Targets[]={V(250,0,151),V(0,-1100,145),V(925,0,170),V(-1180,0,145)};
    Cam->GetCameraComponent()->SetFieldOfView(View==0 ? 47.f : View==3 ? 80.f : 72.f);
    Cam->SetActorLocationAndRotation(Eyes[View],(Targets[View]-Eyes[View]).Rotation());
    AnimateFace(0);
    UpdateAtmosphere();
    if (Within==FramesPerCase-4)
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Env_M%d_V%d.png"),Variant,View),false,false);
    ++Frame;
}

// Original pose samples are previewed only in this test mode. No new gameplay state is introduced.
void AWardHUD::DrawPoseQA()
{
    constexpr int Cases=6*WardPose::Actions*3, FramesPerCase=16;
    static int Frame=0;
    static AActor *Chair=nullptr, *Bed=nullptr, *Pickup=nullptr;
    int Case=Frame/FramesPerCase, Within=Frame%FramesPerCase;
    if (Case>=Cases)
    {
        FFileHelper::SaveStringToFile(TEXT("90\n"),*(FPaths::ProjectSavedDir()/TEXT("PoseQAComplete.txt")));
        FPlatformMisc::RequestExit(false);
        return;
    }
    int Portrait=Case/(WardPose::Actions*3), Action=Case/3%WardPose::Actions, Phase=Case%3;
    Test=true; CaptureOff=true; Mode=0;
    if (Frame==0)
    {
        Chair=Root();
        Part(Chair,V(-30,0,44),V(49,48,6),0x466970);
        Part(Chair,V(-53,0,70),V(6,48,49),0x466970);
        for(int X:{-49,-11})for(int Y:{-20,20})
            Part(Chair,V(X,Y,20),V(4,4,40),Steel);
        Bed=Root();
        Part(Bed,V(0,0,59),V(216,90,17),Steel);
        Part(Bed,V(0,0,73),V(218,91,11),Snow);
        Part(Bed,V(-89,0,84),V(36,67,12),Snow,1);
        for(int X:{-95,95})for(int Y:{-35,35})
            Part(Bed,V(X,Y,25),V(6,6,50),Steel);
        Pickup=Root();
        Part(Pickup,V(43,0,5),V(17,24,9),0xd7a682,1);
    }
    if(Within==0)
    {
        if(Action==0&&Phase==0)Make(0,Portrait==1||Portrait==2?Portrait:0,Portrait);
        for(int I=1;I<6;++I)if(People[I].Body)People[I].Body->SetActorHiddenInGame(true);
        Dividers->SetActorHiddenInGame(true); Ceiling->SetActorHiddenInGame(true); Curtain->SetActorHiddenInGame(true);
        Chair->SetActorHiddenInGame(Action>1);
        Bed->SetActorHiddenInGame(Action<2||Action>3);
        Pickup->SetActorHiddenInGame(Action!=4);
    }
    auto &P=People[0];
    auto S=WardPose::At(Action,Phase*.5);
    double Scale=P.BodyScale/.145;
    P.P=V(S[WardPose::Forward]*Scale,0,0);
    FQuat Rotation=R(S[WardPose::Pitch],0,0).Quaternion()*
                   FQuat(V::UpVector,FMath::DegreesToRadians(S[WardPose::Roll]));
    P.Body->SetActorLocationAndRotation(P.P+V(0,0,S[WardPose::Height]*Scale),Rotation);
    for(int K=0;K<2;++K)
    {
        P.Legs[K]->SetRelativeRotation(R(S[WardPose::ThighL+K],0,0));
        P.Knees[K]->SetRelativeRotation(R(S[WardPose::ShinL+K],0,0));
        P.Arms[K]->SetRelativeRotation(R(S[WardPose::ArmL+K],0,K?-6:6));
        P.Elbows[K]->SetRelativeRotation(R(S[WardPose::ElbowL+K],0,0));
    }
    P.SkinArms();
    Time+=1.f/60;
    AnimateFace(0);
    V Target(0,0,85),Eye(310,-320,200);
    if(Action==2||Action==3) { Target=V(0,0,85); Eye=V(240,-390,230); }
    Cam->GetCameraComponent()->SetFieldOfView(50.f);
    Cam->SetActorLocationAndRotation(Eye,(Target-Eye).Rotation());
    if(Within==FramesPerCase-4)
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Pose_P%d_A%d_T%d.png"),Portrait,Action,Phase),false,false);
    ++Frame;
}
