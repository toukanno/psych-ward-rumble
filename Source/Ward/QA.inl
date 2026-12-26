// In-process fixtures run only during an explicit WardTest launch.
void AWardHUD::RecordQA(){
    const FString Runtime=FString::Printf(TEXT("%d.%d.%d %s"),ENGINE_MAJOR_VERSION,ENGINE_MINOR_VERSION,
        ENGINE_PATCH_VERSION,GDynamicRHI?GDynamicRHI->GetName():TEXT("None"));
    FFileHelper::SaveStringToFile(Runtime,*(FPaths::ProjectSavedDir()/TEXT("Runtime.txt")));
    // 実際のRHIと設定を保存。未登録の項目と無効な設定(0)を区別する。
    FString GraphicsCVars = TEXT("Setting,Value\n");
    for (const TCHAR *Setting : {TEXT("r.Nanite"),TEXT("r.Nanite.ProjectEnabled"),TEXT("r.TextureStreaming"),
             TEXT("r.Streaming.PoolSize"),TEXT("r.MotionBlurQuality"),TEXT("r.EyeAdaptationQuality")})
    {
        auto *ConsoleSetting=IConsoleManager::Get().FindConsoleVariable(Setting);
        GraphicsCVars+=FString(Setting)+TEXT(",")+
            (ConsoleSetting ? FString::FromInt(ConsoleSetting->GetInt()) : FString(TEXT("unavailable")))+TEXT("\n");
    }
    FFileHelper::SaveStringToFile(GraphicsCVars,*(FPaths::ProjectSavedDir()/TEXT("GraphicsCVars.csv")));
    FString Result;
    auto Check=[&](const TCHAR* Key,bool Pass){Result+=FString::Printf(TEXT("%s=%d\n"),Key,int(Pass));};
    auto Fresh=[&](int SlotRole){
        BeginRound(SlotRole);
        NextCall=-1;
        for(auto &P:People){P.Fire=10;P.Power=10;}
    };
    Fresh(0);
    for(int SlotRole=0;SlotRole<3;SlotRole++){
        Fresh(SlotRole);
        TSet<int> Faces;
        for(auto &P:People)Faces.Add(P.Portrait);
        Check(*FString::Printf(TEXT("UniqueSlotRole%d"),SlotRole),Faces.Num()==6);
    }
    Fresh(0);
    for(int i=0;i<3;i++){Damage(3,i,120,V(0,-1,0));People[i].Wait=.01f;}
    Play(.016f);
    bool OK=true;
    for(int i=0;i<3;i++){
        auto &A=People[i];
        OK&=A.Body->GetActorRotation().Equals(R(0,90,0),.01)&&LookYaw==90&&A.HP==100&&A.Safe>1&&A.Body->GetActorScale3D().Equals(V::OneVector)&&A.V.IsNearlyZero();
        for(int j=0;j<i;j++)OK&=V::Dist2D(A.P,People[j].P)>=103;
        Damage(3,i,99,V(1,0,0));OK&=A.HP==100;
    }
    Check(TEXT("Respawn"),OK);
    Fresh(0);
    People[0].P=V(165,674,0); People[3].P=V(165,815,0);People[4].P=V(165,320,0);People[5].P=V(-550,-410,0);People[0].Fire=0;
    for(int frame=0;frame<19 && Shots.IsEmpty();frame++)Play(.016f);
    Play(.016f);
    Check(TEXT("ClearShot"),People[0].Target==4&&Shots.Num()==1&&Shots[0].V.Y<0);
    bool Rooms=true;
    for(int k=0;k<6;k++){
        auto D=Door(k);double Sign=FMath::Sign(D.Y);
        Rooms&=InReach(D-V(0,100*Sign,0),k)&&!InReach(D+V(140,-55*Sign,0),k)&&!InReach(Door((k+1)%6),k);
        V Side=D+V(148,0,0);
        Rooms&=!Sight(Side+V(0,100,0),Side-V(0,100,0));
        Rooms&=Bay(Constrain(Side-V(0,Sign*100,0),Side+V(0,Sign*200,0)))==-1;
    }
    Check(TEXT("DoorBoundary"),Rooms);
    {
    auto Travel=[this](V Pos,V Goal){
        for(int Tick=0;Tick<540;Tick++){
            if(V::Dist2D(Pos,Goal)<18)return true;
            V Direction=RightLane(Pos,(ViaDoor(Pos,Goal)-Pos).GetSafeNormal());
            Pos=Constrain(Pos,Pos+Direction.GetClampedToMaxSize(1)*8.66);
            if(WallHit(Pos,29))return false;
        }
        return false;
    };
    bool ReturnTrip=true,Adjacent=true,BehindBed=true,Redirect=true;
    for(int k=0;k<6;k++){
        const auto Inside=[](int Id){auto D=Door(Id);return D+V(0,FMath::Sign(D.Y)*206,0);};
        V Start=Inside(k);
        ReturnTrip &= Travel(Start,V::ZeroVector) && Travel(V::ZeroVector,Start);
        BehindBed &= Travel(V(Start.X+142,FMath::Sign(Start.Y)*1230,0),V::ZeroVector);
        for(int j=0;j<6;j++)if(j!=k){
            Adjacent &= Travel(Start,Inside(j));
            Redirect &= Travel(Door(k)-V(0,FMath::Sign(Start.Y)*12,0),Inside(j));
        }
    }
    Check(TEXT("RoundTrips"),ReturnTrip);
    Check(TEXT("RoomTransfer"),Adjacent);
    Check(TEXT("BehindBed"),BehindBed);
    Check(TEXT("RetargetRoom"),Redirect);
    bool Bed=true,Locker=true,Window=true,DoorGap=true,Slide=true,Seat=true;
    for(int k=0;k<6;++k){
        V EntryPoint=Door(k);
        double Sy=FMath::Sign(EntryPoint.Y);
        for(double Dx:{-1.,1.})for(double Dy:{-1.,1.}){
            auto At=[&](double X,double Y){return V(EntryPoint.X+X,Sy*Y,0);};
            Bed &= WallHit(At(Dx*57.,1185+Dy*110),0) && !WallHit(At(Dx*58.,1185+Dy*110),0);
            Locker &= WallHit(At(-163+Dx*46,1226+Dy*32),0) && !WallHit(At(-163+Dx*47,1226+Dy*32),0);
            DoorGap &= !WallHit(At(Dx*77,730+Dy*12),29) && WallHit(At(Dx*78,730+Dy*12),29);
            V Stop=Constrain(At(Dx*145,600),At(Dx*192,810));
            Slide &= FMath::Abs(Stop.Y)<=688.01 && FMath::Abs(Stop.X)>190;
            Window &= FMath::Abs(Constrain(At(154,950),At(154,1690)).Y)<=1280;
            Seat &= Constrain(At(0,460),V(920,Sy*680,0)).X<=708.;
        }
    }
    Check(TEXT("BedCorners"),Bed);
    Check(TEXT("LockerCorners"),Locker);
    Check(TEXT("DoorGap"),DoorGap);
    Check(TEXT("WallSlide"),Slide);
    Check(TEXT("WindowLimit"),Window);
    Check(TEXT("SeatLimit"),Seat);
    bool AllySafe=true;
    for(int k=0;k<6;k++){
        V D=Door(k),Shift(0,FMath::Sign(D.Y)*9,0);
        AllySafe &= Bay(SeparateFighter(D+Shift,Shift*-3,true))==k && Bay(SeparateFighter(D+Shift,Shift*-3,false))==-1;
    }
    Check(TEXT("FriendlyPush"),AllySafe);
    Check(TEXT("AimFade"),AimOpacity(1280)==1. && AimOpacity(1281)<.5 && AimOpacity(1281)>0);
    Check(TEXT("PillowRadius"),PillowHit==68.);
    Fresh(0);
    People[0].P=V(155,600,0);
    People[3].P=V(155,829,0);
    Shots.Add({Root(),V(155,655,114),V(0,4000,0),0,0});
    Play(.045f);
    Check(TEXT("ThinWall"),Shots.IsEmpty()&&People[3].HP==100);
    Check(TEXT("WallImpact"),WallFlash>0 && FMath::Abs(LastWallImpact.Y-703.)<1.);
    Fresh(0);
    Check(TEXT("ImpactReset"),WallFlash==0);
    }
    Fresh(1);
    CallState=2; CallBay=4; CallTime=1;Couple[0]=4;Couple[1]=5;Responder=0;
    People[0].P=Door(4)-V(0,100,0);Points[1]=6;
    Play(.016f);
    Check(TEXT("KnockWin"),Mode==2&&Points[1]==7&&People[0].Knocks==1&&!CallState&&Shots.Num()==12&&
          V::Dist2D(Shots[0].P,Shots[6].P)>120);
    Damage(0,3,200,V(1,0,0));
    Check(TEXT("FrozenScore"),Points[1]==7&&People[3].HP==100);
    Fresh(0);
    Check(TEXT("Restart"),Shots.IsEmpty()&&Points[0]==0&&Points[1]==0&&Left==90);
    CallState=2;CallTime=.001f;CallBay=4;Couple[0]=1;Couple[1]=2;Responder=3;
    Play(.016f);
    Check(TEXT("Timeout"),Points[0]==1&&!Private(1)&&!Private(2));
    Fresh(0);Left=.001f;Play(.016f);
    Check(TEXT("Draw"),Mode==2&&Points[0]==Points[1]&&Left==0);
    Fresh(0);
    bool Passing=true;
    for(int k=0;k<6;k++){
        V D=Door(k),Shift(0,155*FMath::Sign(D.Y),0),A=D-Shift,B=D+Shift;
        bool Crossed=false;
        for(int n=0;n<150;n++){
            auto Go=[&](V Start,V Goal,V Other){
                V Move=RightLane(Start,(ViaDoor(Start,Goal)-Start).GetSafeNormal());
                V Push=(Start-Other).GetSafeNormal()*FMath::Max(0.,103.-V::Dist2D(Start,Other))*.38;
                return Constrain(Start,Start+Move.GetClampedToMaxSize(1)*8.66+Push);
            };
            V Prev=A;
            A=Go(A,D+Shift,B);B=Go(B,D-Shift,Prev);
            if(Bay(A)==k&&Bay(B)<0&&V::Dist2D(A,D)>97&&V::Dist2D(B,D)>97){Crossed=true;break;}
        }
        Passing&=Crossed;
    }
    Check(TEXT("Passing"),Passing);
    Fresh(0);
    Points[0]=6;
    Damage(0,3,150,V(0,1,0));
    Damage(0,4,150,V(0,1,0));
    Check(TEXT("DoubleKO"),Points[0]==7&&People[4].HP==100&&Mode==2);
    Fresh(0);NextCall=91;People[1].Wait=1;
    UpdateCall(.01f);
    Check(TEXT("ExcludeKO"),!CallState);
    People[1].Wait=0;
    bool Pair=true;
    for(int j=0;j<3;j++){
        Fresh(j);NextCall=91;UpdateCall(.01f);
        Pair&=CallState==1&&Couple[0]!=Couple[1];
        for(int i:Couple)Pair&=i>0&&People[i].Job==0;
    }
    Check(TEXT("Pair"),Pair);
    int A=Couple[0],B=Couple[1];
    People[A].P=Door(4)+V(-50,155,0);
    UpdateCall(.02f);
    Check(TEXT("OneWaiting"),CallState==1&&!People[A].Body->IsHidden()&&Curtain->IsHidden());
    People[B].P=Door(4)+V(50,155,0);
    UpdateCall(.02f);
    Check(TEXT("SevenSeconds"),CallState==2&&CallTime==7&&!Curtain->IsHidden());
    Damage(0,A,150,V(0,1,0));
    Check(TEXT("HiddenSafe"),People[A].HP==100&&People[A].Body->IsHidden()&&People[B].Body->IsHidden());
    const float BeforePause=RoundTime;
    Mode=3;Play(.05f);Check(TEXT("Pause"),Left==90&&CallTime==7&&RoundTime==BeforePause);
    Mode=1;EndCall(-1);
    Check(TEXT("Restore"),!People[A].Body->IsHidden()&&!People[B].Body->IsHidden()&&Curtain->IsHidden()&&!CallState);
    NextCall=91;People[A].P=People[B].P=V::ZeroVector;
    UpdateCall(.01f);People[A].Safe=People[B].Safe=.1f;
    UpdateCall(8);
    Check(TEXT("Abort"),!CallState&&People[A].Safe==0&&People[B].Safe==0&&Points[0]+Points[1]==0);
    Fresh(1);CallState=2;CallTime=.001f;Left=.001f;CallBay=4;Responder=0;Couple[0]=4;Couple[1]=5;
    People[0].P=Door(4)-V(0,100,0);Points[1]=6;Play(.016f);
    // ブザーと同時のノックは得点。試合終了より後に切れるタイマーは得点にしない。
    const bool AtBuzzer=Points[0]==0&&Points[1]==7&&Mode==2;
    Fresh(0);Left=.001f;CallState=2;CallTime=.01f;CallBay=4;Couple[0]=1;Couple[1]=2;Responder=3;
    People[3].P=V::ZeroVector;
    Play(.016f);
    Check(TEXT("FinalFrame"),AtBuzzer&&Mode==2&&Left==0&&Points[0]==0&&Points[1]==0&&
          FMath::Abs(RoundTime-.001f)<.00001f);
    Fresh(0);
    Check(TEXT("Cleanup"),Curtain->IsHidden()&&Shots.Num()==0&&!CallState&&Points[1]==0);
    Practice=true;Left=.01f;Points[0]=6;Award(0);Play(.02f);
    Check(TEXT("Practice"),Mode==1&&Left==.01f&&Points[0]==7);
    Practice=false;
    Play(.02f);
    Check(TEXT("PracticeToNormal"),Mode==2&&Points[0]==7);
    const float FinishedTime=RoundTime;
    Play(.05f);
    Check(TEXT("FrozenSimulation"),Mode==2&&RoundTime==FinishedTime&&Points[0]==7);

    Fresh(1);
    CallState=2;CallTime=.01f;CallBay=4;Couple[0]=4;Couple[1]=5;Responder=0;
    People[0].P=Door(4)-V(0,100,0);
    NoCall=true;Play(.02f);
    Check(TEXT("DisableActiveCall"),!CallState&&Points[0]==0&&Points[1]==0&&Curtain->IsHidden());
    NoCall=false;

    // The same round seed and step schedule must produce the same gameplay
    // positions even if the title and previous match ran for longer.
    Fresh(0);
    int Seed=MatchCode;
    for(int Step=0;Step<12;Step++)Play(.016f);
    V Locations[6];for(int i=0;i<6;i++)Locations[i]=People[i].P;
    const float SimulatedTime=RoundTime, OriginalTime=Time;
    Time+=39;
    ReplaySeed=true;
    Fresh(0);
    bool Replay=MatchCode==Seed&&RoundTime==0;
    for(int Step=0;Step<12;Step++)Play(.016f);
    for(int i=0;i<6;i++)Replay&=Locations[i].Equals(People[i].P,.01);
    Check(TEXT("ReplayPhase"),Replay&&RoundTime==SimulatedTime);
    Time=OriginalTime;

    // Longer trace comparison with active attacks and specials, not only initial movement.
    auto Trace=[&](){
        FString Data;
        for(auto &P:People){P.Fire=0;P.Power=0;}
        for(int Frame=0;Frame<300;++Frame)
        {
            if(Mode==1)Play(1.f/30);
            if(Frame%30!=29)continue;
            Data+=FString::Printf(TEXT("%d,%d,%d,%d,%d,%d"),Frame,Mode,Points[0],Points[1],CallState,Shots.Num());
            for(const auto &P:People)Data+=FString::Printf(TEXT(",%d:%d:%d:%d:%d"),
                static_cast<int32>(FMath::RoundToInt(P.P.X*10)),static_cast<int32>(FMath::RoundToInt(P.P.Y*10)),
                FMath::RoundToInt(P.HP*10),P.Target,
                FMath::RoundToInt(P.Wait*100));
            Data+=TEXT("\n");
        }
        return Data;
    };
    Fresh(0);
    const FString FirstTrace=Trace();
    Time+=173;ReplaySeed=true;Fresh(0);
    const FString SecondTrace=Trace();
    Time=OriginalTime;
    Check(TEXT("ReplayTrace"),FirstTrace==SecondTrace&&!FirstTrace.IsEmpty());
    FFileHelper::SaveStringToFile(FirstTrace+TEXT("---\n")+SecondTrace,
        *(FPaths::ProjectSavedDir()/TEXT("ReplayTrace.txt")));
    Fresh(0);
    FString ValidKeys, DuplicateKeys, MissingKeys, ReservedKeys, CustomKeys, LegacyKeys;
    for(int i=0;i<ActionCount;i++){
        if(i<10)LegacyKeys+=(i==0?EKeys::RightMouseButton:InitialKeys[i]).ToString()+TEXT(",");
        ValidKeys+=InitialKeys[i].ToString()+TEXT(",");
        DuplicateKeys+=InitialKeys[i==1?0:i].ToString()+TEXT(",");
        ReservedKeys+=(i==0?EKeys::Escape:InitialKeys[i]).ToString()+TEXT(",");
        CustomKeys+=(i==0?EKeys::Z:InitialKeys[i]).ToString()+TEXT(",");
        if(i!=3 && i<10)MissingKeys+=InitialKeys[i].ToString()+TEXT(",");
    }
    FKey Restored[ActionCount];
    bool Valid=RestoreKeys(ValidKeys,Restored);
    auto DefaultsRestored=[&](){for(int i=0;i<ActionCount;i++)if(Restored[i]!=InitialKeys[i])return false;return true;};
    Valid&=DefaultsRestored();
    Valid&=RestoreKeys(LegacyKeys,Restored)&&Restored[0]==EKeys::RightMouseButton&&Restored[10]==EKeys::LeftControl;
    Valid&=RestoreKeys(CustomKeys,Restored)&&Restored[0]==EKeys::Z;
    for(const FString &Bad : {DuplicateKeys,MissingKeys,ReservedKeys,ValidKeys+TEXT("W,"),FString(TEXT("invalid"))}){
        Valid&=!RestoreKeys(Bad,Restored)&&DefaultsRestored();
    }
    Check(TEXT("KeySettingsRestore"),Valid);
    Fresh(0);
    bool Bends=true;
    for(auto &Person:People){
        int Sides=0;
        for(int degrees=0;degrees<=120;degrees+=10){
            for(int k=0;k<2;k++)Person.Elbows[k]->SetRelativeRotation(R(degrees,0,0));
            Person.SkinArms();
            for(auto &Arm:Person.Sleeves){
                Sides|=1<<Arm.Side;
                for(int i=0;i<Arm.Rest.Num();i++){
                    auto P=Arm.Current[i];
                    Bends&=!P.ContainsNaN()&&FMath::Abs(V::Dist(P,Arm.Pivot)-V::Dist(Arm.Rest[i],Arm.Pivot))<.002;
                    if(Arm.Weights[i]==1)Bends&=P.Equals(Arm.Pivot+R(degrees,0,0).RotateVector(Arm.Rest[i]-Arm.Pivot),.002);
                }
            }
        }
        Bends&=Sides==3;
    }
    Check(TEXT("Elbows"),Bends);
    Fresh(0);
    // Lower slot index is farther away: swept intersection must pick nearer slot.
    People[0].P=V(0,-300,0);
    People[3].P=V(0,250,0);People[4].P=V(0,0,0);People[5].P=V(600,500,0);
    V From(0,-250,114),To(0,350,114);
    double Fraction=2;
    const bool Nearest=ProjectileContact(0,From,To,true,Fraction)==4 && Fraction>=0 && Fraction<.5;
    People[4].Safe=1;
    const bool PassSafe=ProjectileContact(0,From,To,true,Fraction)==3;
    People[4].Safe=0;People[4].Dash=.2f;
    const bool PassDash=ProjectileContact(0,From,To,true,Fraction)==3;
    Check(TEXT("SweptContact"),Nearest&&PassSafe&&PassDash);
    Fresh(0);
    People[0].P=V(165,500,0);People[3].P=V(165,850,0);
    People[4].P=V(-450,0,0);People[5].P=V(450,0,0);
    From=V(165,550,114);To=V(165,930,114);
    const bool WallFirst=ProjectileContact(0,From,To,false,Fraction)<0&&Fraction<1;
    People[4].P=V(165,610,0);
    const bool TargetFirst=ProjectileContact(0,From,To,false,Fraction)==4&&Fraction<.3;
    Check(TEXT("SweptWall"),WallFirst&&TargetFirst);
    Fresh(0);
    RoundArena=1;
    const bool Stage=WallHit(V(440,0,0),29)&&!WallHit(V(0,0,0),29)&&
        !Sight(V(440,-200,0),V(440,200,0))&&Sight(V(0,-200,0),V(0,200,0))&&
        Constrain(V(440,-200,0),V(440,200,0)).Y<0;
    RoundArena=0;
    Check(TEXT("LoungeCollision"),Stage);
    Fresh(0);
    RoundTarget=3;RoundDuration=45;Left=45;Points[0]=2;Award(0);
    const bool Short=Mode==2&&Points[0]==3;
    Fresh(0);RoundTarget=10;RoundDuration=120;Left=120;Points[0]=7;
    Play(.016f);
    Check(TEXT("RoundPresets"),Short&&Mode==1&&Left>119);
    Fresh(0);

    bool KneeBends=true;
    for(auto &Person:People)
    {
        int Sides=0;
        for(int degrees=0;degrees<=100;degrees+=10)
        {
            for(int k=0;k<2;k++)Person.Knees[k]->SetRelativeRotation(R(degrees,0,0));
            Person.SkinArms();
            for(auto &Leg:Person.TrouserLegs)
            {
                Sides|=1<<Leg.Side;
                for(int i=0;i<Leg.Rest.Num();i++)
                {
                    auto P=Leg.Current[i];
                    KneeBends&=!P.ContainsNaN()&&FMath::Abs(V::Dist(P,Leg.Pivot)-V::Dist(Leg.Rest[i],Leg.Pivot))<.002;
                    if(Leg.Weights[i]==1)KneeBends&=P.Equals(Leg.Pivot+R(degrees,0,0).RotateVector(Leg.Rest[i]-Leg.Pivot),.002);
                }
            }
        }
        KneeBends&=Sides==3;
    }
    Check(TEXT("Knees"),KneeBends);
    {
    Check(TEXT("MatchLabel"),FString(WardOutcome(2,2))==TEXT("引き分け")&&FString(WardOutcome(7,6))==TEXT("勝利！")&&FString(WardOutcome(3,5))==TEXT("敗北"));
    Fresh(0);
    People[0].Wait=.002f;People[0].HP=0;Left=.001f;Play(.02f);
    Check(TEXT("FinalRespawn"),Mode==2&&People[0].HP==0&&People[0].Wait>0&&!ShowRespawn());
    // Keep the standard clock and target. Delay attacks, then KO the player in the last second.
    Fresh(0);
    for(auto &P:People){P.Fire=95;P.Power=95;}
    for(int Step=0;Step<356;++Step)AdvanceMatch(.25f);
    Damage(3,0,120,V(0,-1,0));
    const bool LastSecond=Mode==1&&FMath::Abs(Left-1.)<.001&&ShowRespawn();
    for(int Step=0;Step<4;++Step)AdvanceMatch(.25f);
    const bool TimedOut=Mode==2&&Left==0&&People[0].Wait>0&&!ShowRespawn();
    AdvanceMatch(.25f);
    Check(TEXT("FullTimeout"),LastSecond&&TimedOut&&Mode==2&&Points[0]==0&&Points[1]==1&&
          FMath::Abs(RoundTime-90.f)<.005f);
    Fresh(0);Points[1]=6;Damage(3,0,120,V(0,-1,0));
    Check(TEXT("FinalScoreRespawn"),Mode==2&&Points[1]==7&&People[0].Wait>0&&!ShowRespawn());
    Fresh(0);
    People[0].Wait=.001f;People[0].Power=3;
    People[3].P=SpawnLane(0,false);People[4].P=People[3].P+V(100,0,0);
    Play(.016f);
    Check(TEXT("SafeLane"),V::Dist2D(People[0].P,People[3].P)>300&&People[0].Power<3);
    Fresh(0);
    People[0].P=V::ZeroVector;
    // 味方の狙いが重なったときの加算分を含めても3番が次点になる距離に置く。
    People[3].P=V(285,0,0);People[4].P=V(-285,0,0);People[5].P=V(0,600,0);
    People[0].Target=4;
    Play(.001f);
    Check(TEXT("AimStable"),People[0].Target==4);
    People[4].Wait=2;People[0].Charging=true;People[0].Fire=.3f;
    Play(.001f);
    Check(TEXT("AimReplace"),People[0].Target==3&&Shots.Num()==1&&Shots[0].V.X>0);
    People[3].Safe=1;
    Play(.001f);
    Check(TEXT("AimShield"),People[0].Target==5);
    Fresh(1);
    CallState=2;CallTime=5;CallBay=4;Couple[0]=4;Couple[1]=5;Responder=0;
    People[0].P=V::ZeroVector;People[4].P=V(0,112,0);People[5].P=V(0,230,0);
    Play(.01f);
    Check(TEXT("ExcludePrivate"),People[0].Target==3);
    Fresh(0);
    // 横移動で射線を離れる前に、味方を通過して奥の敵に当たる距離を使う。
    People[0].P=V(-400,0,0);People[1].P=V(-210,0,0);People[3].P=V(-45,0,0);
    const bool PassAlly=ProjectileContact(0,V(-370,0,114),V(-45,0,114),true,Fraction)==3;
    Shots.Add({Root(),V(-370,0,114),V(1280,0,0),0,0});
    for(int k=0;k<12&&!Shots.IsEmpty();k++)Play(.04f);
    Check(TEXT("AllyShot"),PassAlly&&People[1].HP==100&&People[3].HP==86&&Shots.IsEmpty());
    {
        // 撃ち返した枕は医療側の弾。帰路に入った味方を通過し、元の投手には枕の威力で当たる。
        Fresh(1);
        People[0].P=V::ZeroVector;
        People[3].P=V(-245,0,0);
        People[0].Quilt.Start(People[0].Job,180.);
        Shots.Add({Root(),V(-80,0,114),V(1280,0,0),3,0});
        Play(.02f);
        Check(TEXT("QuiltReflect"),Shots.Num()==1 && Shots[0].Reflected && Shots[0].Owner==0 &&
              Shots[0].V.X==-1280 && Shots[0].Distance==0 && Shots[0].Age==0 &&
              People[0].HP==100 && People[0].Quilt.Impact>0 && !People[0].Quilt.Active());
        const bool Cooling=!People[0].Quilt.Start(People[0].Job,180.);
        Shots.Add({Root(),People[0].P+V(-72,0,114),V(1280,0,0),3,0});
        Play(.01f);
        Check(TEXT("QuiltSingle"),Cooling && People[0].HP==86 && Shots.Num()==1 && Shots[0].Reflected);
        People[1].P=V(-120,0,0);
        for(int Step=0; Step<20 && !Shots.IsEmpty(); ++Step) Play(.01f);
        Check(TEXT("QuiltReturn"),Shots.IsEmpty() && People[1].HP==100 && People[3].HP==86 && Deal[0]==14);

        Fresh(0);
        People[0].P=V(-245,0,0);
        People[3].P=V::ZeroVector;
        Shots.Add({Root(),V(-80,0,114),V(1280,0,0),0,0});
        Play(.02f);
        Check(TEXT("QuiltDefaultCPU"),Options[15]==1 && Shots.IsEmpty() &&
              People[3].HP==86 && People[3].Quilt.Cooldown==0.);

        // 巡回中は投球準備を解除し、新たな投球・必殺技・密会を止める。巡回後は再開する。
        Fresh(0);
        People[0].P=V::ZeroVector;
        People[3].P=V(190,0,0);
        Patrol.Advance(10.99,Left,false,0);
        NextCall=91;
        UpdateCall(.001f);
        const bool Waiting=Patrol.Warning() && !CallState;
        People[0].Charging=true;
        People[0].Fire=.2f;
        People[0].Power=People[3].Power=People[3].Fire=0;
        Play(.02f);
        const bool QuietOnly=Patrol.Quiet() && !CallState;
        Check(TEXT("PatrolQuiet"),QuietOnly && !People[0].Charging && !People[3].Charging &&
              Shots.IsEmpty() && ShotCount==0 && Casts[0]==0 && Casts[1]==0);
        Patrol.Advance(WardPatrol::QuietSeconds,Left,false,0);
        Play(.01f);
        Check(TEXT("PatrolOverlap"),Waiting && QuietOnly && !Patrol.Active() && CallState==1 && Casts[0]==1);

        // 判子は落下前にダメージを与えず、着地時に一度だけ命中・空振りを決める。
        Fresh(2);
        People[0].P=V(-360,0,0);
        People[3].P=V::ZeroVector;
        Shots.Add({Root(),V::ZeroVector,V::ZeroVector,-2,.50f,0});
        Play(.01f);
        const bool Falling=Shots.Num()==1 && !Shots[0].Landed && People[3].HP==100;
        Play(.01f);
        const bool Approved=Shots.Num()==1 && Shots[0].Landed && Shots[0].Connected &&
                            People[3].HP==66 && Callout==TEXT("承認済");
        Play(.01f);
        Check(TEXT("StampHit"),Falling && Approved && People[3].HP==66 && Hits[2]==1);
        Shots.Add({Root(),People[0].P,V::ZeroVector,-2,.50f,0});
        Play(.02f);
        Check(TEXT("StampMiss"),Shots.Num()==2 && Shots[1].Landed && !Shots[1].Connected &&
              People[0].HP==100 && People[3].HP==66 && Callout==TEXT("要再提出"));

        // 誰にも当たらずにワゴンが壁に衝突した時だけ荷台の枕が飛び出す。
        Fresh(1);
        People[0].P=V(165,676,0);
        People[0].Drive=V(0,1,0);
        People[0].V=People[0].Drive*1640.;
        People[0].Dash=.2f;
        Play(.025f);
        auto CargoCount=[this](){
            int Count=0;
            for(const auto &Item:Cargo) if(Item.Body) ++Count;
            return Count;
        };
        Check(TEXT("CartSpill"),People[0].Dash==0 && !People[0].SpecialHit &&
              CargoCount()==WardCargo::Count && Shots.IsEmpty());
        Fresh(0);
        Check(TEXT("CartReset"),CargoCount()==0);
    }
    Shots.Add({Root(),V(0,0,114),V(1280,0,0),0,.8f});
    Shots[0].Distance=ThrowRange-5;
    Play(.01f);
    Check(TEXT("ShotDistance"),Shots.IsEmpty());
    Fresh(0);
    for(auto &P:People)P.Wait=100;
    for(int step=0;step<179;step++)AdvanceMatch(.5f);
    bool ClockOK=Mode==1 && FMath::Abs(Left-.5)<.001;
    AdvanceMatch(.5f);
    ClockOK &= Mode==2&&Left==0;
    // フレーム落ちで残り時間を消費しきった場合、追加の物理ステップを進めない。
    Fresh(1);Left=.125f;CallState=2;CallTime=1;CallBay=4;Couple[0]=4;Couple[1]=5;Responder=0;
    People[0].P=Door(4)-V(0,100,0);
    AdvanceMatch(.5f);
    Check(TEXT("SlowClock"),ClockOK&&Mode==2&&Left==0&&RoundTime==.125f&&Points[0]==0&&Points[1]==0);
    Fresh(0);
    bool ClearBodies=true,Recover=true,Hide=true;
    for(int RoomIndex=0;RoomIndex<6;RoomIndex++){
        V Entry=Door(RoomIndex);
        const double YSign=FMath::Sign(Entry.Y);
        for(int Side:{-1,1}){
            V Wall=Entry+V(164*Side,-41*YSign,0);
            for(int Dir=0;Dir<4;Dir++){
                V Position=Wall;
                V Impulse=R(0,Dir*90,0).RotateVector(V(740,0,0));
                for(int Frame=0;Frame<45;Frame++){
                    Position=Constrain(Position,Position+Impulse/60.);
                    Impulse*=FMath::Exp(-.1);
                    const FQuat Attitude=R(560.*Frame/60.,Dir*90,260.*Frame/60.).Quaternion();
                    double Scale=KnockScale(Position,2.5f-Frame/60.f,Attitude);
                    for(double Z:{0.,35.,95.,145.,188.}){
                        V Axis=Position+Attitude.RotateVector(V(0,0,Z))*Scale;
                        ClearBodies&=!WallHit(Axis,42*Scale);
                    }
                }
            }
            float Distance=1;
            for(int step=-5;step<=5;step++){
                V Eye=BehindPlayer(Wall,R(0,-90*YSign+step*3,0),Side,.016f,Distance);
                Hide&=CameraOverlap(Wall,Eye,true,Distance);
            }
            V Away=V::ZeroVector;
            for(int step=0;step<60;step++){
                float Before=Distance;
                V Eye=BehindPlayer(Away,R::ZeroRotator,Side,.016f,Distance);
                Recover&=Distance>=Before && Distance-Before<=.13f;
                if(step==59)Recover&=Distance>.99f&&!CameraOverlap(Away,Eye,true,Distance)
                    &&CameraOverlap(Eye,Eye,false,Distance)&&!CameraOverlap(Away,Eye,false,Distance);
            }
        }
    }
    Check(TEXT("KOBodyWall"),ClearBodies);
    Check(TEXT("CameraHide"),Hide);
    Check(TEXT("CameraRecover"),Recover);
    bool MorphOK=true;
    FString Measurements=TEXT("Style,Expression,ChangedVertices,PeakDeltaCm\n");
    Fresh(0);
    for(auto& Person:People){
        const int Style=Person.Portrait;
        auto& Rig=Rigs[Style];
        if(!Rig)Rig=MakeShared<FWardRig>(Style);
        if(!Rig->Individual){Measurements+=FString::Printf(TEXT("%d,Fallback,0,0\n"),Style);continue;}
        for(int Pass=0;Pass<2;Pass++){
            float Smile=Pass?0.f:.85f,Jaw=Pass?.82f:0.f;
            TArray<V> BonesOnly=Person.Neutral,Corrected=Person.Neutral;
            MorphOK&=Rig->Solve(Person,BonesOnly,0,0,Smile,Jaw,0,false,false);
            MorphOK&=Rig->Solve(Person,Corrected,0,0,Smile,Jaw,0,false,true);
            int Changed=0;double MaxDelta=0;
            for(int i=0;i<Corrected.Num();i++){
                double Delta=V::Dist(BonesOnly[i],Corrected[i]);
                MorphOK&=FMath::IsFinite(Delta);
                if(Delta>1e-5)Changed++;
                MaxDelta=FMath::Max(Delta,MaxDelta);
            }
            Measurements+=FString::Printf(TEXT("%d,%s,%d,%.8f\n"),Style,Pass?TEXT("Jaw"):TEXT("Smile"),Changed,MaxDelta);
            MorphOK&=Changed>0&&MaxDelta<10;
        }
    }
    Check(TEXT("CorrectiveDelta"),MorphOK);
    bool NeckOK=true;
    FString Seam=TEXT("Style,Motion,UniqueRim,PeakGapCm,Frame,NormalError\n");
    const R Poses[]={R(0,60,0),R(28,0,0),R(-34,0,0),R(6,8,5),R(18,42,15),R(-25,17,9),R(34,10,25)};
    const TCHAR* Motions[]={TEXT("turn"),TEXT("lookUp"),TEXT("nod"),TEXT("run"),TEXT("throw"),TEXT("cart"),TEXT("hurt")};
    for(int Slot=0;Slot<6;Slot++){
        auto& Person=People[Slot];
        if(!Person.Skin || !Person.Head){NeckOK=false;continue;}
        TSet<int32> UniqueRim;
        // 不整合な頂点IDを参照する前に検出し、異常をテスト結果に残す。
        bool ValidRim=true;
        for(int Id:Person.RimVertices){
            if(!Person.BindIndices.IsValidIndex(Id) || !Person.Neutral.IsValidIndex(Id) ||
               !Person.Normal.IsValidIndex(Id)){
                ValidRim=false;
                break;
            }
            UniqueRim.Add(Person.BindIndices[Id]);
        }
        if(!ValidRim || UniqueRim.Num()!=50){NeckOK=false;continue;}
        for(int Action=0;Action<7;Action++){
            double Peak=-1.,WorstNormal=0.;
            int WorstFrame=0;
            for(int Sample=0;Sample<=10;Sample++){
                const R Probe=Poses[Action]*FMath::Cos(PI*Sample/10.);
                Person.LastFace=Time-1;
                AnimateFace(Slot,&Probe);
                const auto* Section=Person.Skin->GetProcMeshSection(0);
                if(!Section || Section->ProcVertexBuffer.Num()!=Person.Neutral.Num()){NeckOK=false;break;}
                const FQuat Rotation=Person.Head->GetRelativeRotation().Quaternion();
                for(int Id:Person.RimVertices){
                    const auto& Vertex=Section->ProcVertexBuffer[Id];
                    const double Gap=V::Dist(Rotation.RotateVector(Vertex.Position),Person.Neutral[Id]);
                    const double NormalDelta=V::Dist(Rotation.RotateVector(Vertex.Normal),Person.Normal[Id]);
                    NeckOK &= Gap<.001 && NormalDelta<.001;
                    if(Gap>Peak){Peak=Gap;WorstFrame=Sample;}
                    WorstNormal=FMath::Max(WorstNormal,NormalDelta);
                }
            }
            Seam+=FString::Printf(TEXT("%d,%s,%d,%.9f,%d,%.9f\n"),Person.Portrait,Motions[Action],UniqueRim.Num(),Peak,WorstFrame,WorstNormal);
        }
    }
    Check(TEXT("NeckRim"),NeckOK);
    FFileHelper::SaveStringToFile(Seam,*(FPaths::ProjectSavedDir()/TEXT("NeckRim.csv")));
    FFileHelper::SaveStringToFile(Measurements,*(FPaths::ProjectSavedDir()/TEXT("ExpressionDelta.csv")));
    }
    FFileHelper::SaveStringToFile(Result,*(FPaths::ProjectSavedDir()/TEXT("Cases.txt")));
}
