// In-process fixtures run only during an explicit WardTest launch.
void AWardHUD::RecordQA(){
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
    Fresh(1);
    CallState=2; CallBay=4; CallTime=1;Couple[0]=4;Couple[1]=5;Responder=0;
    People[0].P=Door(4)-V(0,100,0);Points[1]=6;
    Play(.016f);
    Check(TEXT("KnockWin"),Mode==2&&Points[1]==7&&People[0].Knocks==1&&!CallState&&Shots.Num()==12);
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
    Check(TEXT("FinalFrame"),Points[0]==0&&Points[1]==7&&Mode==2);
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
                FMath::RoundToInt(P.P.X*10),FMath::RoundToInt(P.P.Y*10),FMath::RoundToInt(P.HP*10),P.Target,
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
    FString ValidKeys, DuplicateKeys, MissingKeys, ReservedKeys, CustomKeys;
    for(int i=0;i<10;i++){
        ValidKeys+=InitialKeys[i].ToString()+TEXT(",");
        DuplicateKeys+=InitialKeys[i==1?0:i].ToString()+TEXT(",");
        ReservedKeys+=(i==0?EKeys::Escape:InitialKeys[i]).ToString()+TEXT(",");
        CustomKeys+=(i==0?EKeys::Z:InitialKeys[i]).ToString()+TEXT(",");
        if(i!=3)MissingKeys+=InitialKeys[i].ToString()+TEXT(",");
    }
    FKey Restored[10];
    bool Valid=RestoreKeys(ValidKeys,Restored);
    auto DefaultsRestored=[&](){for(int i=0;i<10;i++)if(Restored[i]!=InitialKeys[i])return false;return true;};
    Valid&=DefaultsRestored();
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

    FFileHelper::SaveStringToFile(Result,*(FPaths::ProjectSavedDir()/TEXT("Cases.txt")));
}
