// Deterministic, opt-in QA movie. The camera and HUD use the live player
// and production game state, including a genuine KO and a normal respawn.
if(FParse::Param(FCommandLine::Get(),TEXT("WardTour"))){
    static int Frame=0;
    static FString Table=TEXT("Location,Frame,Side,Wait,Safe,CameraX,CameraY,CameraZ,Roll,FootX,FootY,HeadX,HeadY,HeadScale,Room,Ready\n");
    constexpr int Span=104;
    int Place=Frame/Span,Tick=Frame%Span;
    if(Place>=10){
        FFileHelper::SaveStringToFile(Table,*(FPaths::ProjectSavedDir()/TEXT("Tour.csv")));
        PlayerOwner->ConsoleCommand(TEXT("quit"));return;
    }
    Test=true;
    const int TeamSlot=Place%2;
    const int Sign=Place<6?(Place<3?-1:1):(Place%2?-1:1);
    if(Tick==0){
        Lead=3;
        BeginRound(TeamSlot);
        ShoulderView=false;
        NextCall=-1;
        for(auto& P:People){P.Power=10;P.Fire=10;}
        Dividers->SetActorHiddenInGame(false);
        Dividers->SetActorScale3D(V(1,1,.23));
        Ceiling->SetActorHiddenInGame(true);
        Left=9.75f;
        Points[TeamSlot]=6;
        GuideTime=0;
    }
    auto& User=People[0];
    const V Entry=Place<6?Door(Place):V(Place<8?-664:664,Sign*1090.,0);
    const V Direction(0,-Sign,0);
    Time+=.05f;
    if(Tick<34){
        const V Dest=Entry+V(0,Sign*(Place<6?286.-Tick*15.:143.-Tick*6.),0);
        V Change=Tick==0?V::ZeroVector:Dest-User.P;
        User.P=Dest;
        User.Safe=0;
        ApplyMotion(User,0,Change.Size2D()*20,.05f,Direction,Change);
        User.Impact=FMath::Max(0.f,User.Impact-.05f);
        if(Tick==6)Damage(3,0,10,V::ZeroVector);
        HitClock=FMath::Max(0.f,HitClock-.05f);
        if(TeamSlot&&Place<6&&Tick>=8&&Tick<33){
            CallState=2;CallBay=Place;Responder=0;Couple[0]=3;Couple[1]=4;CallTime=5;
            Curtain->SetActorLocation(Entry);Curtain->SetActorHiddenInGame(false);
        }
        if(CallState&&Tick==33)EndCall(-1);
    }else{
        if(Tick==34)Damage(3,0,110,Direction);
        Play(.05f);
    }
    const V Eye=OverheadEye(User.P,.19,2.,Time);
    Cam->GetCameraComponent()->SetFieldOfView(78);
    Cam->SetActorLocationAndRotation(Eye,R(-39,0,0));
    UpdateVisibility(Eye);
    for(int I=0;I<6;++I)AnimateFace(I);
    GuideOpen=Frame==0;
    Show();
    if(GuideOpen)FScreenshotRequest::RequestScreenshot(TEXT("Help.png"),true,false);
    GuideOpen=false;
    const V Foot=Project(User.P),Head=Project(User.P+V(0,0,173));
    Table+=FString::Printf(TEXT("%d,%d,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.2f,%.2f,%.2f,%.2f,%.5f,%d,%d\n"),
        Place,Tick,TeamSlot,User.Wait,User.Safe,Eye.X,Eye.Y,Eye.Z,Cam->GetActorRotation().Roll,
        Foot.X,Foot.Y,Head.X,Head.Y,User.Head->GetComponentScale().Z,Bay(User.P),int(ReadyToKnock()));
    if(Tick%2==1)FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Tour%d.png"),Frame/2),true,false);
    ++Frame;
    return;
}
