// Inspect the actual procedural mesh section after posing, in world space.
namespace
{
bool MeasureRenderedSeam(const FContender &P, double &MaxGap, double &MinDot, int &Samples, double &MaxUVPixels)
{
    MaxGap=0; MinDot=1; Samples=0; MaxUVPixels=0;
    if (!P.Skin || !P.SeamReady || P.TorsoRimMeshes.Num()!=2)
        return false;
    auto Face=P.Skin->GetProcMeshSection(0);
    if (!Face || !Face->bSectionVisible || !P.Skin->GetMaterial(0) ||
        Face->ProcVertexBuffer.Num()!=P.FaceRimSlots.Num() || P.FaceRimSlots.Num()!=P.FaceRimBack.Num())
        return false;
    if (!P.SkinPreviewReady)
    {
        // 通常の撮影では旧素材への暗黙の切替や、表情更新での追加UV消失を検知する。
        if (P.ViewMix.Num()!=Face->ProcVertexBuffer.Num() || P.Pores.Num()!=P.ViewMix.Num())return false;
        bool SideSeen=false, FrontSeen=false, RearSeen=false;
        for (int K=0;K<P.ViewMix.Num();++K)
        {
            const auto &Point=Face->ProcVertexBuffer[K];
            const auto &Mix=P.ViewMix[K];
            if (Point.UV2.ContainsNaN() || Point.UV3.ContainsNaN() ||
                (Point.UV2-P.Pores[K]).Size()>.00001 || (Point.UV3-Mix).Size()>.00001)return false;
            if (P.FaceRimSlots[K]>=0 || Point.Color.A>127)continue;
            SideSeen|=Mix.X>.9;
            FrontSeen|=Mix.X<.1 && Mix.Y<.5;
            RearSeen|=Mix.X<.1 && Mix.Y>.5;
        }
        if (!SideSeen || !FrontSeen || !RearSeen)return false;
    }
    TSet<int> Seen;
    for (int I=0; I<Face->ProcVertexBuffer.Num(); ++I)
    {
        int Slot=P.FaceRimSlots[I];
        if (Slot<0) continue;
        if (Slot>=50) return false;
        const int Half=P.FaceRimBack[I];
        const int Col=WardSeam::Column(Slot,Half!=0);
        if (Half>1 || Col<0) return false;
        auto Mesh=P.TorsoRimMeshes[Half];
        const int Panel=P.ReducedTorso ? 1 : 0;
        auto Torso=Mesh ? Mesh->GetProcMeshSection(Panel) : nullptr;
        if (P.TorsoPreview!=P.ReducedTorso || !Torso || !Torso->bSectionVisible)return false;
        auto Other=Mesh->GetProcMeshSection(1-Panel);
        if ((Other && Other->bSectionVisible) || !Mesh->GetMaterial(Panel) ||
            Mesh->GetMaterial(Panel)!=Mesh->GetMaterial(0))return false;
        const int IndexCount=Torso->ProcIndexBuffer.Num();
        if (IndexCount<=0 || IndexCount%3!=0 || Torso->ProcVertexBuffer.Num()<26)return false;
        if (P.ReducedTorso && (!Other || IndexCount>=Other->ProcIndexBuffer.Num()))return false;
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
        const double Side=FMath::Sin(PI*(double(Slot)/WardSeam::Half-.5));
        const auto Reference=WardSeam::Sample(P.Job,Half!=0,Side);
        const double Pixels=WardSeam::UVError({F.UV1.X,F.UV1.Y},{B.UV0.X,B.UV0.Y},Reference);
        const auto ReferenceColor=WardCollarTint(P.Portrait,200.,Side).ToFColor(false);
        if(!FMath::IsFinite(Pixels) || F.Color!=B.Color || !WardSeam::MatchesTint(B.Color,ReferenceColor))
            return false;
        MaxUVPixels=FMath::Max(MaxUVPixels,Pixels);
        Seen.Add(Half*26+Col);
        ++Samples;
    }
    // 左右境界の2頂点は正面・背面の両方を検査する。
    return Seen.Num()==52 && Samples==52;
}
}
// A real rendered QA turntable, invoked only with -WardVisualQA.
// Captures 6 portraits x 3 uniforms x 10 viewpoints without altering normal play.
void AWardHUD::DrawVisualQA()
{
    const bool Details=FParse::Param(FCommandLine::Get(),TEXT("WardDetailShots"));
    const bool Throwing=FParse::Param(FCommandLine::Get(),TEXT("WardThrowShots"));
    static_assert(UE_ARRAY_COUNT(ThrowPose)==35,"Check shoulder camera poses against the new throw motion");
    const int Views=Throwing?4:Details?6:10, FramesPerView=(Throwing || Details)?24:12, Total=6*3*Views;
    static int Frame = 0;
    static FString SeamReport=TEXT("Portrait,Uniform,View,MaxGapCm,MinNormalDot,Samples,Valid,MaxUVPixels,ReducedTorso\n");
    int Case = Frame / FramesPerView, Within = Frame % FramesPerView;
    if (Case >= Total)
    {
        FFileHelper::SaveStringToFile(SeamReport, *(FPaths::ProjectSavedDir()/TEXT("VisualSeam.csv")));
        FFileHelper::SaveStringToFile(FString::FromInt(Total), *(FPaths::ProjectSavedDir() / TEXT("VisualQAComplete.txt")));
        PlayerOwner->ConsoleCommand(TEXT("quit"));
        return;
    }
    int Portrait = Case / (3 * Views), Job = Case / Views % 3, View = Case % Views;
    const int Shot=Throwing?View+16:Details?View+10:View;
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
        P.Fire = P.Dash = P.Windup = 0.f;
        for (int I = 0; I < 2; ++I)
        {
            P.Legs[I]->SetRelativeRotation(R::ZeroRotator);
            P.Knees[I]->SetRelativeRotation(R::ZeroRotator);
            P.Arms[I]->SetRelativeRotation(R(0, 0, I ? -6. : 6.));
            P.Elbows[I]->SetRelativeRotation(R(6, 0, 0));
        }
        P.SkinArms();
        P.Body->SetActorLocationAndRotation(P.P, R::ZeroRotator);
        if (FParse::Param(FCommandLine::Get(),TEXT("WardSkinSSSPreview")) && !P.SkinPreviewReady)
        {
            FFileHelper::SaveStringToFile(TEXT("Missing SSS preview material"),*(FPaths::ProjectSavedDir()/TEXT("VisualQAError.txt")));
            PlayerOwner->ConsoleCommand(TEXT("quit"));
            return;
        }
        const TCHAR *Problem=nullptr;
        if(!P.FittedGroom && !FParse::Param(FCommandLine::Get(),TEXT("WardNoHair")))
            Problem=TEXT("Missing fitted groom asset. Rebuild character materials.");
        if(FParse::Param(FCommandLine::Get(),TEXT("WardFaceDetails")) && !P.FaceDetails.IsValid())
            Problem=TEXT("Face detail anchors could not be fitted");
        if(FParse::Param(FCommandLine::Get(),TEXT("WardSecondaryMotion")) &&
            (!P.Secondary.IsValid() || !P.Secondary->Tips || P.Sleeves.Num()!=4 || P.TrouserLegs.Num()!=4))
            Problem=TEXT("Missing hair or cloth preview");
        if(FParse::Param(FCommandLine::Get(),TEXT("WardSockPreview")) && P.SockHalves!=4)
            Problem=TEXT("Incomplete ankle preview");
        if(Problem)
        {
            FFileHelper::SaveStringToFile(Problem,*(FPaths::ProjectSavedDir()/TEXT("VisualQAError.txt")));
            PlayerOwner->ConsoleCommand(TEXT("quit"));
            return;
        }
        if (!P.Skin || !P.SeamReady)
        {
            FFileHelper::SaveStringToFile(TEXT("Missing face geometry or seam material"), *(FPaths::ProjectSavedDir() / TEXT("VisualQAError.txt")));
            PlayerOwner->ConsoleCommand(TEXT("quit"));
            return;
        }
    }
    auto &P = People[0];
    // DrawHUD runs after scene submission. Hold transforms through the capture and its readback.
    if (Within < FramesPerView - 5)
    {
        Time += 1.f/60;
        if (Throwing)
        {
            // 通常プレイと同じ腕・肘の回転、表情を使い、撮影中は投球時刻を固定。
            P.Fire=float(WardShoulder::FireTime(View));
            ApplyMotion(P,0,0.,1.f/60,V(1,0,0));
        }
        else if (Shot==7 || Shot==8 || Shot==12 || Shot==13)
        {
            P.Blend=1.f;
            ApplyMotion(P,0,Shot==7 ? 165.:435.,1.f/60,V(1,0,0));
        }
        if (Shot==9 || Shot==11)P.Impact=.19f;
        AnimateFace(0);
        const bool Whole=Shot>=6 && Shot<=8;
        double Yaw=Shot<4 ? Shot*90.:Shot==7 ? 45.:Shot==8 ? -45.:0.;
        double Elevation=Shot==4 ? 27.:Shot==5 ? -22.:0.;
        V Aim=Whole ? P.Body->GetActorLocation()+V(0,0,88) : P.Head->GetComponentLocation()+V(0,0,5);
        double Distance=Whole?440.:106.;
        if (Throwing)
        {
            const auto &Angle=WardShoulder::Shots[View];
            Yaw=Angle.Yaw; Elevation=Angle.Elevation;
            Aim=P.Arms[0]->GetComponentLocation()+V(0,-5,4);
            Distance=WardShoulder::ShotDistance;
        }
        else if (Details)
        {
            // 口元・眉、被弾時の開口、後頭部、服、足首の正面・背面。
            const auto Head=P.Head->GetComponentTransform();
            if(Shot==10 || Shot==11)
            {
                Aim=Head.TransformPosition(V(5,0,Shot==10?12.:7.)*P.FaceScale);
                Distance=Shot==10?52.:35.;
                Yaw=Shot==10?0.:12.;
            }
            else if (Shot==12)
            {
                Aim=Head.TransformPosition(V(-2,0,12)*P.FaceScale);
                Yaw=150.; Elevation=10.; Distance=78.;
            }
            else if (Shot==13)
            {
                Aim=P.Body->GetActorLocation()+V(0,0,103);
                Yaw=-35.; Distance=268.;
            }
            else
            {
                Aim=P.Body->GetActorLocation()+V(0,0,13);
                Yaw=Shot==14?15.:165.; Elevation=7.; Distance=88.;
            }
        }
        V Eye=Aim+R(Elevation,Yaw,0).RotateVector(V(Distance,0,0));
        Cam->GetCameraComponent()->SetFieldOfView(Throwing?float(WardShoulder::ShotFOV):Whole?47.f:42.f);
        Cam->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
    }
    if (Within == FramesPerView - 4)
    {
        double Gap, Dot, UVPixels;
        int Samples;
        bool Valid=MeasureRenderedSeam(P,Gap,Dot,Samples,UVPixels);
        if (Throwing)
        {
            // 画像だけが揃っていても、投球姿勢に入っていない静止画を合格させない。
            const auto &Expected=ThrowPose[WardShoulder::Shots[View].Frame];
            const V Link=P.Elbows[0]->GetComponentLocation()-P.Arms[0]->GetComponentLocation();
            const V Actual=P.Body->GetActorQuat().UnrotateVector(Link.GetSafeNormal());
            const V Goal=V(Expected[0],Expected[1],Expected[2]).GetSafeNormal();
            Valid=Valid && P.Sleeves.Num()==4 && !Actual.ContainsNaN() && V::DotProduct(Actual,Goal)>.9999;
        }
        SeamReport+=FString::Printf(TEXT("%d,%d,%d,%.8f,%.8f,%d,%d,%.8f,%d\n"),Portrait,Job,Shot,Gap,Dot,Samples,int(Valid),UVPixels,int(P.ReducedTorso));
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Neck_P%02d_J%d_V%02d.png"), Portrait, Job, Shot), false, false);
    }
    ++Frame;
}

// Environment comparisons are kept separate from the neck turntable. All variants share camera positions.
void AWardHUD::DrawEnvironmentQA()
{
    constexpr int Variants=7, Views=3, FramesPerCase=24;
    static int Frame=0;
    int Case=Frame/FramesPerCase, Within=Frame%FramesPerCase;
    if (Case>=Variants*Views)
    {
        // Part()で共有している素材のみを集計する。全シーンの描画コール数とは別。
        const FString Stats=FString::Printf(TEXT("Requests,Distinct\n%d,%d\n"),PaintRequests,Paints.Num());
        FFileHelper::SaveStringToFile(Stats,*(FPaths::ProjectSavedDir()/TEXT("EnvironmentMaterials.csv")));
        FFileHelper::SaveStringToFile(TEXT("21\n"),*(FPaths::ProjectSavedDir()/TEXT("EnvironmentQAComplete.txt")));
        PlayerOwner->ConsoleCommand(TEXT("quit"));
        return;
    }
    int Variant=Case/Views, View=Case%Views;
    // 任意の比較撮影。実際の間接照明ではなく床からの拡散光を補助光で近似する。
    const bool Study=FParse::Param(FCommandLine::Get(),TEXT("WardLightPreview"));
    if(Frame==0 && Study)
    {
        for(int Side : {-1,1})
        {
            auto Fill=NewObject<UPointLightComponent>(Room);
            Fill->SetupAttachment(Room->GetRootComponent());
            Fill->SetRelativeLocation(V(185,Side*355.,58));
            Fill->SetAttenuationRadius(640.f);
            Fill->SetCastShadows(false);
            Fill->RegisterComponent();
            WardLights.Add({Fill,FLinearColor(.77f,.83f,.74f),195.f});
        }
        auto &Post=Cam->GetCameraComponent()->PostProcessSettings;
        Post.bOverride_AutoExposureMethod=true;
        Post.AutoExposureMethod=AEM_Histogram;
        Post.bOverride_AutoExposureMinBrightness=true;
        Post.bOverride_AutoExposureMaxBrightness=true;
        Post.AutoExposureMinBrightness=-.3f;
        Post.AutoExposureMaxBrightness=.3f;
    }
    Test=true; CaptureOff=true; Mode=1; ShoulderView=true;
    if (Within==0)
    {
        Options[17] = Variant<=3 ? Variant : Variant==5 ? 3 : 0;
        Options[18] = Variant==5;
        Options[19] = Variant==4 || Variant==6;
        Options[20] = Variant==4 || Variant==6;
        Options[16] = Variant==6;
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
    const V Eyes[]={V(110,0,151),V(-160,-600,220),V(100,0,230)};
    const V Targets[]={V(250,0,151),V(0,-1100,145),V(925,0,170)};
    Cam->GetCameraComponent()->SetFieldOfView(View==0 ? 47.f : 72.f);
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
        PlayerOwner->ConsoleCommand(TEXT("quit"));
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
