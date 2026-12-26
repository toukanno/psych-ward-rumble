// In-process fixtures run only during an explicit WardTest launch.
void AWardHUD::RecordQA(){
    const FString Runtime=FString::Printf(TEXT("%d.%d.%d %s"),ENGINE_MAJOR_VERSION,ENGINE_MINOR_VERSION,
        ENGINE_PATCH_VERSION,GDynamicRHI?GDynamicRHI->GetName():TEXT("None"));
    FFileHelper::SaveStringToFile(Runtime,*(FPaths::ProjectSavedDir()/TEXT("Runtime.txt")));
    FString Result;
    auto Check=[&](const TCHAR* Key,bool Pass){Result+=FString::Printf(TEXT("%s=%d\n"),Key,int(Pass));};
    auto Fresh=[&](int SlotRole){
        BeginRound(SlotRole);
        NextCall=-1;
        for(auto &P:People){P.Fire=10;P.Power=10;}
    };
    FWardRoute Guide,LeftPath,RightPath;
    V Goal(0,880,0);
    const V NearGoal(0,875,0);
    bool Quiet=FollowRoute(Guide,NearGoal,Goal,.05f,0).IsNearlyZero();
    Quiet&=FollowRoute(Guide,NearGoal-V(0,11,0),Goal,.05f,0).IsNearlyZero();
    Quiet&=!FollowRoute(Guide,NearGoal-V(0,30,0),Goal,.05f,0).IsNearlyZero();
    Check(TEXT("Arrival"),Quiet);
    const V Jam(0,600,0);
    const auto L=FollowRoute(LeftPath,Jam,Goal,.05f,-1);
    const auto Rhs=FollowRoute(RightPath,Jam,Goal,.05f,1);
    Check(TEXT("DoorLanes"),L.X<0&&Rhs.X>0&&Rhs.Y>0&&L.Y>0);
    FWardRoute Block;
    V JammedPos(0,1038,0), Beyond(0,1230,0);
    for(int Tick=0;Tick<8;++Tick)FollowRoute(Block,JammedPos,Beyond,.05f,0);
    Check(TEXT("Detour"),Block.Hold>0&&FMath::Abs(Block.Detour.X)>60&&Sight(JammedPos,Block.Detour,28));
    V Committed=Block.Detour;
    for(int Tick=0;Tick<5;++Tick)FollowRoute(Block,JammedPos,Beyond,.05f,0);
    Check(TEXT("StableTurn"),Block.Hold>0&&Block.Detour.Equals(Committed));
    bool Clearance=true;
    for(int SideSign:{-1,1}){
        V Along(SideSign,0,0);
        Clearance&=!CartPath(Along*612,Along*680,Along)&&CartPath(Along*680,Along*550,-Along);
        Clearance&=!CartPath(V(170,552*SideSign,0),V(170,703*SideSign,0),V(0,SideSign,0));
        Clearance&=CartPath(V(0,552*SideSign,0),V(0,803*SideSign,0),V(0,SideSign,0));
    }
    Check(TEXT("CartClearance"),Clearance);
    bool Roster=true,Names=true,FocusOK=true;
    int OldLead=Lead;
    for(Lead=0;Lead<4;Lead++){
        Fresh(0);
        TSet<FString> Unique;
        for(auto& A:People)Unique.Add(WardNames[A.Portrait]);
        Names&=Unique.Num()==6;
        for(int k=0;k<3;k++)Roster&=People[k].Portrait==PatientTeams[Lead][k];
        const V Active=DisplaySpot(Lead,Lead,true,140,0),Other=DisplaySpot(Lead,(Lead+1)%4,true,140,0);
        FocusOK&=Active.X<Other.X&&FMath::IsNearlyEqual(Active.Y/(Active.X-184),Other.Y/(Other.X-184),.0001);
        FocusOK&=FMath::Abs(Active.Z+140-DisplaySpot(Lead,Lead,true,155,0).Z-155)<5;
    }
    Lead=OldLead;
    Check(TEXT("ParticipantNames"),Names);
    Check(TEXT("LineupRoster"),Roster);
    Check(TEXT("SelectionFocus"),FocusOK);
    Fresh(0);
    People[1].Route=Block;
    Damage(3,1,35,V(0,1,0));
    Check(TEXT("ResetRoute"),!People[1].Route.Active&&People[1].Route.Hold==0);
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
    auto Travel=[](V Pos,V Goal){
        FWardRoute Path;
        for(int Tick=0;Tick<540;Tick++){
            if(V::Dist2D(Pos,Goal)<18)return true;
            V Direction=RightLane(Pos,FollowRoute(Path,Pos,Goal,.0281f,0));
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
    Fresh(1);
    CallState=2; CallBay=4; CallTime=1;Couple[0]=4;Couple[1]=5;Responder=0;
    People[0].P=Door(4)-V(0,100,0);Points[1]=6;
    Play(.016f);
    Check(TEXT("KnockNotice"),NoticeSide==1&&Notice.Contains(TEXT("医療 +1"))&&NoticeTime>0);
    Check(TEXT("KnockWin"),Mode==2&&Points[1]==7&&People[0].Knocks==1&&!CallState&&Shots.Num()==12);
    Damage(0,3,200,V(1,0,0));
    Check(TEXT("FrozenScore"),Points[1]==7&&People[3].HP==100);
    Fresh(0);
    Check(TEXT("Restart"),Shots.IsEmpty()&&Points[0]==0&&Points[1]==0&&Left==90);
    CallState=2;CallTime=.001f;CallBay=4;Couple[0]=1;Couple[1]=2;Responder=3;
    Play(.016f);
    Check(TEXT("TimeoutNotice"),NoticeSide==0&&Notice.Contains(TEXT("時間切れ"))&&Notice.Contains(TEXT("患者 +1")));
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
    bool Hidden=true;
    const bool OldView=ShoulderView;
    for(bool View:{true,false}){
        ShoulderView=View;
        for(auto Spot:{Door(4),V::ZeroVector,People[A].P}){
            UpdateVisibility(Spot);
            Hidden &= People[A].Body->IsHidden() && People[B].Body->IsHidden();
        }
    }
    ShoulderView=OldView;
    Check(TEXT("ViewPrivacy"),Hidden);
    Check(TEXT("HiddenSafe"),People[A].HP==100&&People[A].Body->IsHidden()&&People[B].Body->IsHidden());
    Mode=3;Play(.05f);Check(TEXT("Pause"),Left==90&&CallTime==7);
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
    Check(TEXT("NoStaleHint"),Responder==-1&&NoticeTime<=0&&Notice.IsEmpty()&&CallTime==0);
    Check(TEXT("Cleanup"),Curtain->IsHidden()&&Shots.Num()==0&&!CallState&&Points[1]==0);
    Practice=true;Left=.01f;Points[0]=6;Award(0);Play(.02f);
    Check(TEXT("Practice"),Mode==1&&Left==.01f&&Points[0]==7);
    Practice=false;
    Fresh(0);
    bool Outfit=true,Forearm=true,BackAtSize=true;
    FString DressChecks=TEXT("Style,Details,Vertices,HandScale,ForearmRotationCm,RestoredHeadScale\n");
    for(int Slot=0;Slot<6;++Slot){
        auto& Person=People[Slot];
        auto* Trim=Person.Trim?Person.Trim->GetProcMeshSection(0):nullptr;
        Outfit&=Trim&&Person.TrimPieces==(Person.Job==1?4:Person.Job==2?8:7);
        if(Trim){
            Outfit&=Trim->ProcVertexBuffer.Num()>350&&Person.Trim->GetMaterial(0)==Person.SkinDetail;
            for(const auto& Pt:Trim->ProcVertexBuffer)
                Outfit&=!Pt.Position.ContainsNaN()&&Pt.Normal.X>0&&Pt.UV0.X>.14&&Pt.UV0.X<.35&&Pt.UV0.Y>.16&&Pt.UV0.Y<.49;
        }
        Person.WristTwist[0]=18.f;Person.WristTwist[1]=-18.f;
        Person.SkinArms();
        double Motion=0.;
        for(auto& Arm:Person.Sleeves){
            for(int K=0;K<Arm.Current.Num();++K){
                const V Q=Arm.Rest[K]-Arm.Pivot;
                Forearm&=FMath::Abs((Arm.Current[K]-Arm.Pivot).Size()-Q.Size())<.002;
                if(Q.Z<-170.*Person.AvatarScale)Motion=FMath::Max(Motion,V::Dist(Arm.Rest[K],Arm.Current[K]));
            }
        }
        Forearm&=Motion>.2&&Motion<6;
        Person.WristTwist[0]=Person.WristTwist[1]=0;
        Person.SkinArms();
        const V BaseScale=Person.Head->GetComponentScale();
        Person.HP=0;Person.Wait=.55f;
        Play(.016f);
        Person.Wait=.001f;Play(.016f);
        const V Recovered=Person.Head->GetComponentScale();
        BackAtSize&=Person.Wait==0&&Person.HP>0&&BaseScale.Equals(Recovered,.0001)&&Recovered.Equals(V::OneVector,.0001);
        DressChecks+=FString::Printf(TEXT("%d,%d,%d,%.4f,%.5f,%.6f\n"),Person.Portrait,Person.TrimPieces,
            Trim?Trim->ProcVertexBuffer.Num():0,Person.PalmFactor,Motion,Recovered.Z);
        Fresh(0);
    }
    FFileHelper::SaveStringToFile(DressChecks,*(FPaths::ProjectSavedDir()/TEXT("Wardrobe.csv")));
    Check(TEXT("UniformDetails"),Outfit);
    Check(TEXT("ForearmTwist"),Forearm);
    Check(TEXT("RespawnHead"),BackAtSize);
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
    bool FingerCount=true,Grasp=true,LetGo=true;
    FString HandReport=TEXT("Style,Tips,MinimumTipTravelCm,GripAtHold,GripAfterRelease\n");
    for(int Slot=0;Slot<6;++Slot){
        auto& Actor=People[Slot];
        int TipCount=0;
        double TravelMin=DBL_MAX;
        for(int K=0;K<2;++K){
            Actor.Elbows[K]->SetRelativeRotation(R::ZeroRotator);
            Actor.Grip[K]=1.f;
        }
        Actor.SkinArms();
        for(const auto& SleevePart:Actor.Sleeves){
            for(int Id:SleevePart.Tips){
                ++TipCount;
                TravelMin=FMath::Min(TravelMin,V::Dist(SleevePart.Current[Id],SleevePart.Rest[Id]));
                Grasp&=!SleevePart.Current[Id].ContainsNaN()&&SleevePart.Directions[Id].IsNormalized();
            }
        }
        FingerCount&=TipCount==10;
        Grasp&=TravelMin>1.;
        Actor.Charging=true;
        for(int K=0;K<8;K++)ApplyMotion(Actor,Slot,0,1.f/60,V::ForwardVector,V::ZeroVector);
        const float Holding=Actor.Grip[0];
        Grasp&=Holding>.85f;
        Actor.Charging=false;
        for(int K=0;K<8;K++)ApplyMotion(Actor,Slot,0,1.f/60,V::ForwardVector,V::ZeroVector);
        LetGo&=Actor.Grip[0]<.01f;
        HandReport+=FString::Printf(TEXT("%d,%d,%.4f,%.5f,%.5f\n"),Actor.Portrait,TipCount,TravelMin,Holding,Actor.Grip[0]);
    }
    FFileHelper::SaveStringToFile(HandReport,*(FPaths::ProjectSavedDir()/TEXT("Hands.csv")));
    Check(TEXT("Fingers"),FingerCount);
    Check(TEXT("Grasp"),Grasp);
    Check(TEXT("ReleaseGrip"),LetGo);
    Check(TEXT("MatchLabel"),FString(WardOutcome(2,2))==TEXT("引き分け")&&FString(WardOutcome(7,6))==TEXT("勝利！")&&FString(WardOutcome(3,5))==TEXT("敗北"));
    Fresh(0);
    People[0].Wait=.002f;People[0].HP=0;Left=.001f;Play(.02f);
    Check(TEXT("FinalRespawn"),Mode==2&&People[0].HP==0&&People[0].Wait>0);
    Fresh(0);
    People[0].Wait=.001f;People[0].Power=3;
    People[3].P=SpawnLane(0,false);People[4].P=People[3].P+V(100,0,0);
    Play(.016f);
    Check(TEXT("SafeLane"),V::Dist2D(People[0].P,People[3].P)>300&&People[0].Power<3);
    Fresh(0);
    People[0].P=V::ZeroVector;
    People[3].P=V(285,0,0);People[4].P=V(-285,0,0);People[5].P=V(0,500,0);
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
    People[0].P=V(-400,0,0);People[1].P=V(-180,0,0);People[3].P=V(130,0,0);
    Shots.Add({Root(),V(-370,0,114),V(1280,0,0),0,0});
    for(int k=0;k<12&&!Shots.IsEmpty();k++)Play(.04f);
    Check(TEXT("AllyShot"),People[1].HP==100&&People[3].HP<100);
    Fresh(0);
    Shots.Add({Root(),V(0,0,114),V(1280,0,0),0,.8f});
    Shots[0].Distance=ThrowRange-5;
    Play(.01f);
    Check(TEXT("ShotDistance"),Shots.IsEmpty());
    Fresh(0);
    for(auto &P:People)P.Wait=100;
    for(int step=0;step<179;step++)AdvanceMatch(.5f);
    bool ClockOK=Mode==1 && FMath::Abs(Left-.5)<.001;
    AdvanceMatch(.5f);
    Check(TEXT("SlowClock"),ClockOK&&Mode==2&&Left==0);
    Fresh(0);
    bool Used=false;
    bool EdgeOK=!KnockInput(false,false,Used,6.f) && KnockInput(false,true,Used,5.f) &&
                !KnockInput(false,true,Used,4.f) && !KnockInput(false,false,Used,3.f);
    Check(TEXT("KnockOnce"),EdgeOK);
    Check(TEXT("InterventionDelay"),!KnockInput(true,false,Used,3.01f)&&KnockInput(true,false,Used,2.89f));
    Fresh(1);
    CallState=2;CallBay=4;CallTime=5;Couple[0]=4;Couple[1]=5;Responder=0;
    People[0].Wait=1;
    UpdateCall(.01f);
    Check(TEXT("ReliefNurse"),Responder==2 && People[Responder].Job==1);
    EndCall(-1);
    bool CurtainSafe=true,AboveBed=true,Shoulders=true,LimitOK=true,SafeHeight=true,ReachOK=true;
    for(int RoomId=0;RoomId<6;++RoomId){
        V Entry=Door(RoomId);
        int Sy=Entry.Y<0?-1:1;
        for(int Dir:{-1,1}){
            float Len=1;
            V Eye=BehindPlayer(Entry-V(0,80*Sy,0),R(0,-90*Sy,0),Dir,.016f,Len,RoomId);
            CurtainSafe &= Bay(Eye)<0 && Len<1;
            Len=1;
            V High=BehindPlayer(Entry+V(0,244*Sy,0),R(0,-90*Sy,0),Dir,.016f,Len);
            AboveBed &= High.Z>160 && Len>.9f;
            Len=1;
            V Lateral=BehindPlayer(V::ZeroVector,R::ZeroRotator,Dir,.016f,Len);
            Shoulders &= FMath::Abs(Lateral.Y-Dir*64)<.001;
            ReachOK &= InReach(Entry+V(0,Dir*166,0),RoomId) && !InReach(Entry+V(0,Dir*167,0),RoomId);
        }
    }
    for(int Frame=0;Frame<180;Frame++){
        double Z=OverheadHeight(5,2,Frame/60.);
        SafeHeight &= Z<=948 && Z>=600;
        const float From=Frame*2.f;
        for(bool Charge:{false,true}){
            float Next=TrackFacing(From,From+179,492,1.f/30,Charge);
            LimitOK &= FMath::Abs(FMath::FindDeltaAngleDegrees(From,Next))<=(Charge?84.01f:215.01f)/30.f;
        }
    }
    Check(TEXT("CameraCurtain"),CurtainSafe);
    Check(TEXT("CameraBed"),AboveBed);
    Check(TEXT("CameraSide"),Shoulders);
    Check(TEXT("CameraTurn"),LimitOK);
    Check(TEXT("CameraCeiling"),SafeHeight);
    Check(TEXT("KnockReach"),ReachOK);
    Fresh(1);
    bool MarkMatches=true;
    for(int RoomId=0;RoomId<6;++RoomId){
        CallState=2; CallBay=RoomId; Responder=0; Couple[0]=3; Couple[1]=4;
        for(int Dir:{-1,1}){
            for(double X:{0.,36.,81.,99.}){
                const double Limit=FMath::Sqrt(KnockRadius*KnockRadius-X*X);
                People[0].P=Door(RoomId)+V(X,Dir*(Limit-.05),0);
                MarkMatches&=ReadyToKnock();
                People[0].P=Door(RoomId)+V(X,Dir*(Limit+.05),0);
                MarkMatches&=!ReadyToKnock();
            }
        }
    }
    Check(TEXT("KnockBoundary"),MarkMatches);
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
    for(int K=0;K<6;K++)AnimateFace(K);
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
    bool Matching=true;
    FString SurfaceReport=TEXT("Style,Role,Shared,PositionCm,NormalError,FrontUVError,ColorByteDelta\n");
    for(auto& Actor:People){
        if(!Actor.Skin || !Actor.Torso[0] || !Actor.Torso[1] || !Actor.SkinDetail){Matching=false; continue;}
        auto Atlas=Actor.SkinDetail->K2_GetTextureParameterValue(TEXT("Uniform"));
        bool Shared=Atlas && Atlas->GetName()==FString::Printf(TEXT("Scan%d"),Actor.Job);
        double PositionGap=0,NormalGap=0,UvGap=0;
        int TintGap=0;
        auto HeadSection=Actor.Skin->GetProcMeshSection(0);
        for(int Rear=0;Rear<2;Rear++){
            auto BodySection=Actor.Torso[Rear]->GetProcMeshSection(0);
            Shared&=Actor.Torso[Rear]->GetMaterial(0)==Actor.SkinDetail;
            if(!HeadSection || !BodySection || BodySection->ProcVertexBuffer.Num()<26){Matching=false;continue;}
            for(int K=0;K<26;K++){
                const auto& Rib=BodySection->ProcVertexBuffer[K];
                double Best=1.e9;
                int Match=-1;
                for(int Vertex:Actor.RimVertices){
                    double Gap=V::Dist(Actor.Neutral[Vertex]+Actor.Head->GetRelativeLocation(),Rib.Position);
                    if(Gap<Best){Best=Gap;Match=Vertex;}
                }
                if(Match<0){Matching=false;continue;}
                const auto& Skull=HeadSection->ProcVertexBuffer[Match];
                PositionGap=FMath::Max(PositionGap,Best);
                NormalGap=FMath::Max(NormalGap,V::Dist(Actor.Normal[Match],Rib.Normal));
                if(!Rear)UvGap=FMath::Max(UvGap,(Skull.UV1-Rib.UV1).Size());
                TintGap=FMath::Max(TintGap,FMath::Max3(FMath::Abs(int(Skull.Color.R)-Rib.Color.R),
                    FMath::Abs(int(Skull.Color.G)-Rib.Color.G),FMath::Abs(int(Skull.Color.B)-Rib.Color.B)));
            }
        }
        SurfaceReport+=FString::Printf(TEXT("%d,%d,%d,%.8f,%.8f,%.8f,%d\n"),
            Actor.Portrait,Actor.Job,int(Shared),PositionGap,NormalGap,UvGap,TintGap);
        Matching&=Shared && PositionGap<.001 && NormalGap<.001 && UvGap<.00001 && TintGap<=1;
    }
    FFileHelper::SaveStringToFile(SurfaceReport,*(FPaths::ProjectSavedDir()/TEXT("Collar.csv")));
    Check(TEXT("CollarContinuity"),Matching);
    bool PivotOK=true,SettledOK=true,FootFloor=true,DoubleSupport=true,SoleLevel=true,NoDrift=true,Sealed=true;
    bool SealOK=true,CornersOK=true,OpenOK=true;
    FString LipChecks=TEXT("Style,Pairs,Vertices,ClosedGapCm,OpenGapCm,LeftSmileCm,RightSmileCm,PeakStepCm\n");
    FString FloorChecks=TEXT("Style,Rate,PeakSupportErrorCm,PeakBurialCm,IdleGapCm,PlantedDriftCm,PlantedSamples,MinFootGapCm\n");
    bool Winks=true,TongueFollows=true,Contact=true,NoSlip=true,Reverse=true,SideStep=true,Gradual=true,Lean=true,Breath=true;
    FString MotionReport=TEXT("Style,TongueVertices,AvgMouthTravelCm,IdleShoulderCm,MinLegSeparationCm,MaxRunningBlendStep\n");
    for(int PersonIndex=0;PersonIndex<6;++PersonIndex){
        auto& Subject=People[PersonIndex];
        auto& Solver=Rigs[Subject.Portrait];
        if(!Solver||!Subject.Skin){Winks=TongueFollows=Contact=SealOK=CornersOK=OpenOK=false; continue;}
        TArray<V> Relax=Subject.Neutral,Opened=Subject.Neutral;
        TongueFollows&=Solver->Solve(Subject,Relax,0,0,0,0,0,false);
        TongueFollows&=Solver->Solve(Subject,Opened,0,0,0,.74f,0,false);
        double Sum=0;
        double Gap=0,Aperture=0,Lift[2]={},PeakStep=0;
        TArray<V> Last=Relax;
        for(int Stage=-4;Stage<=4;++Stage){
            TArray<V> Face=Subject.Neutral;
            CornersOK&=Solver->Solve(Subject,Face,0,0,Stage*.25f,0,0,false);
            for(const auto& ContactPair:Subject.LipContact){
                Gap=FMath::Max(Gap,FMath::Abs(Face[ContactPair.X].Z-Face[ContactPair.Y].Z));
                Aperture=FMath::Max(Aperture,Opened[ContactPair.X].Z-Opened[ContactPair.Y].Z);
            }
            for(const auto& Corner:Subject.MouthCorners){
                int Id=Corner.Vertex;
                int Side=Subject.BindPose[Id].X>0?0:1;
                CornersOK&=!Face[Id].ContainsNaN();
                if(Stage==4)Lift[Side]=FMath::Max(Lift[Side],Face[Id].Z-Relax[Id].Z);
                if(Stage>-4)PeakStep=FMath::Max(PeakStep,V::Dist(Face[Id],Last[Id]));
            }
            Last=MoveTemp(Face);
        }
        SealOK&=Subject.LipContact.Num()==27&&Gap<.01;
        CornersOK&=Lift[0]>.05&&Lift[1]>.05&&PeakStep<1.;
        OpenOK&=Aperture>.5;
        LipChecks+=FString::Printf(TEXT("%d,%d,%d,%.5f,%.5f,%.5f,%.5f,%.5f\n"),
            Subject.Portrait,Subject.LipContact.Num(),Subject.MouthCorners.Num(),Gap,Aperture,Lift[0],Lift[1],PeakStep);
        for(int Vtx:Subject.TongueVertices){
            Sum+=V::Dist(Opened[Vtx],Relax[Vtx]);
            TongueFollows&=Subject.DepthUV[Vtx].Y<0;
        }
        const double Mean=Sum/FMath::Max(1,Subject.TongueVertices.Num());
        TongueFollows&=Mean>.02 && Mean<4.5;
        for(int EyeIndex=0;EyeIndex<2;EyeIndex++){
            float Controls[21]{};
            Controls[1+10*EyeIndex]=1.f;
            TArray<V> Wink=Subject.Neutral;
            Winks&=Solver->Solve(Subject,Wink,0,0,0,0,0,false,true,Controls);
            Winks&=Subject.Lids[EyeIndex]==1 && Subject.Lids[1-EyeIndex]==0;
            double Shift[2]{};
            for(int n=0;n<Relax.Num();++n){
                const V Q=Subject.BindPose[n];
                if(FMath::Abs(Q.Z-160.7)<1.3 && FMath::Abs(FMath::Abs(Q.X)-3.2)<1.65 && Q.Y>10)
                    Shift[Q.X>0?0:1]+=V::Dist(Relax[n],Wink[n]);
            }
            Winks&=Shift[EyeIndex]>Shift[1-EyeIndex]+.01;
        }
        const V Facing(1,0,0);
        double High=-1.e6,Low=1.e6,MinGap=1.e6,MaxMix=0;
        Subject.Fire=0;
        Sealed&=Subject.Trousers.Num()==4;
        for(auto& Fabric:Subject.Trousers)
            Sealed&=Fabric.Weights.ContainsByPredicate([](float W){return W>0&&W<1;});
        for(int Hz:{30,60}){
            double MaxError=0,Burial=0,IdleGap=0,Drift=0,FootGap=1.e6;
            int Planted=0;
            Subject.P=V::ZeroVector;
            Subject.Grounded=false;
            Subject.Step=0;
            for(int Frame=0;Frame<6*Hz;Frame++){
                V D=Frame<Hz?V::ZeroVector:Frame<2*Hz?V(155,0,0):Frame<3*Hz?V(385,0,0)
                    :Frame<4*Hz?V(-190,0,0):Frame<5*Hz?V(50,175,0):V::ZeroVector;
                V Delta=D/Hz;
                Subject.P+=Delta;
                bool OldPlant[]={Subject.InContact[0],Subject.InContact[1]};
                V OldPos[]={Subject.Ankles[0]->GetComponentLocation(),Subject.Ankles[1]->GetComponentLocation()};
                const bool Same=D.GetSafeNormal().Equals(Subject.LastTravel,.001);
                ApplyMotion(Subject,PersonIndex,D.Size2D(),1.f/Hz,Facing,Delta);
                double Z[]={SoleZ(Subject,0),SoleZ(Subject,1)};
                double Ground=FMath::Min(Z[0],Z[1]);
                MaxError=FMath::Max(MaxError,FMath::Abs(Ground));
                Burial=FMath::Max(Burial,-Ground);
                FootGap=FMath::Min(FootGap,Subject.Ankles[0]->GetComponentLocation().Y-Subject.Ankles[1]->GetComponentLocation().Y);
                for(int K=0;K<2;K++){
                    if(Frame==3*Hz&&OldPlant[K]){
                        PivotOK&=Subject.InContact[K]&&V::Dist2D(OldPos[K],Subject.Ankles[K]->GetComponentLocation())<.05;
                    }
                    if(Frame>5.45*Hz)SettledOK&=V::Dist2D(OldPos[K],Subject.Ankles[K]->GetComponentLocation())<.01;
                    if(D.IsNearlyZero()&&(Frame<Hz||Frame>5.35*Hz))IdleGap=FMath::Max(IdleGap,FMath::Abs(Z[K]));
                    if(Subject.InContact[K]){
                        SoleLevel&=Subject.Ankles[K]->GetUpVector().Z>.99999;
                        if(OldPlant[K]&&Same&&Frame<4*Hz){
                            Drift=FMath::Max(Drift,V::Dist2D(OldPos[K],Subject.Ankles[K]->GetComponentLocation()));
                            Planted++;
                        }
                    }
                }
            }
            FootFloor&=MaxError<.01&&Burial<.01&&FootGap>8.;
            DoubleSupport&=IdleGap<.01;
            NoDrift&=Planted>20&&Drift<.05;
            FloorChecks+=FString::Printf(TEXT("%d,%d,%.6f,%.6f,%.6f,%.6f,%d,%.4f\n"),Subject.Portrait,Hz,MaxError,Burial,IdleGap,Drift,Planted,FootGap);
        }
        Subject.Blend=Subject.RunWeight=0;
        for(int Tick=0;Tick<50;Tick++){
            ApplyMotion(Subject,PersonIndex,0,.05f,Facing,V::ZeroVector);
            const double Y=Subject.Arms[0]->GetRelativeLocation().Z;
            Low=FMath::Min(Low,Y); High=FMath::Max(High,Y);
        }
        Breath&=High-Low>.35&&High-Low<.86;
        for(int Tick=0;Tick<154;Tick++){
            V Direction=Tick<25?Facing:Tick<50?-Facing:Tick<97?V(0,1,0):Tick<132?V(1,-1,0):V::ZeroVector;
            const float Before=Subject.Walk,OldMix=Subject.RunWeight;
            ApplyMotion(Subject,PersonIndex,Direction.IsNearlyZero()?0.:385.,1.f/30,Facing,Direction);
            MaxMix=FMath::Max(MaxMix,FMath::Abs(double(Subject.RunWeight-OldMix)));
            if(Tick==19)Lean&=Subject.Body->GetActorRotation().Pitch < -1.;
            if(Tick==48)Reverse&=Subject.ForwardWeight<-.96f&&FMath::Frac(Subject.Walk-Before+1.f)>.8;
            if(Tick==90)SideStep&=Subject.SideWeight>.97f;
            if(Tick>131)NoSlip&=FMath::Abs(Before-Subject.Walk)<1.e-5;
            V Feet[2];
            for(int Foot=0;Foot<2;Foot++){
                V Floor=Subject.Ankles[Foot]->GetComponentLocation();
                Feet[Foot]=Subject.Body->GetActorTransform().InverseTransformPosition(Floor);
            }
            MinGap=FMath::Min(MinGap,Feet[0].Y-Feet[1].Y);
        }
        Gradual&=MaxMix<.28&&MaxMix>.1;
        Contact&=MinGap>1.;
        MotionReport+=FString::Printf(TEXT("%d,%d,%.5f,%.4f,%.5f,%.4f\n"),
            Subject.Portrait,Subject.TongueVertices.Num(),Mean,High-Low,MinGap,MaxMix);
    }
    FFileHelper::SaveStringToFile(MotionReport,*(FPaths::ProjectSavedDir()/TEXT("Motion.csv")));
    FFileHelper::SaveStringToFile(FloorChecks,*(FPaths::ProjectSavedDir()/TEXT("GroundContact.csv")));
    FFileHelper::SaveStringToFile(LipChecks,*(FPaths::ProjectSavedDir()/TEXT("LipSeal.csv")));
    Check(TEXT("LipSeal"),SealOK);
    Check(TEXT("MouthCorners"),CornersOK);
    Check(TEXT("JawAperture"),OpenOK);
    Check(TEXT("GroundContact"),FootFloor);
    Check(TEXT("DoubleSupport"),DoubleSupport);
    Check(TEXT("AnkleLevel"),SoleLevel);
    Check(TEXT("PivotPlant"),PivotOK);
    Check(TEXT("SettledFeet"),SettledOK);
    Check(TEXT("FootPlant"),NoDrift);
    Check(TEXT("KneeFabric"),Sealed);
    Check(TEXT("WinkSides"),Winks);
    Check(TEXT("TongueJaw"),TongueFollows);
    Check(TEXT("IdleBreath"),Breath);
    Check(TEXT("WallStop"),NoSlip);
    Check(TEXT("FootSeparation"),Contact);
    Check(TEXT("ReverseStride"),Reverse);
    Check(TEXT("SideStep"),SideStep);
    Check(TEXT("GaitBlend"),Gradual);
    Check(TEXT("StartLean"),Lean);
    bool NeckOK=true;
    FString Seam=TEXT("Style,Motion,UniqueRim,PeakGapCm,Frame,NormalError\n");
    const R Poses[]={R(0,60,0),R(28,0,0),R(-34,0,0),R(6,8,5),R(18,42,15),R(-25,17,9),R(34,10,25)};
    const TCHAR* Motions[]={TEXT("turn"),TEXT("lookUp"),TEXT("nod"),TEXT("run"),TEXT("throw"),TEXT("cart"),TEXT("hurt")};
    for(int Slot=0;Slot<6;Slot++){
        auto& Person=People[Slot];
        if(!Person.Skin){NeckOK=false;continue;}
        TSet<int32> UniqueRim;
        for(int Id:Person.RimVertices)UniqueRim.Add(Person.BindIndices[Id]);
        NeckOK &= UniqueRim.Num()==50;
        for(int Action=0;Action<7;Action++){
            double Peak=-1.,WorstNormal=0.;
            int WorstFrame=0;
            for(int Sample=0;Sample<=10;Sample++){
                const R Probe=Poses[Action]*FMath::Cos(PI*Sample/10.);
                Person.LastFace=Time-1;
                AnimateFace(Slot,&Probe);
                const auto* Section=Person.Skin->GetProcMeshSection(0);
                if(!Section){NeckOK=false;break;}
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
    bool Surfaces=true,EyeOK=true,Regions=true,Bindings=true;
    FString Inventory=TEXT("Style,Bones,Mapped,Missing,Controls,Driven,Unused\n"),Details;
    for(auto& P:People){
        const int Id=P.Portrait;
        const auto& Rig=Rigs[Id];
        if(!Rig||!Rig->Individual||!P.Skin){Bindings=Surfaces=false;continue;}
        Inventory+=FString::Printf(TEXT("%d,%d,%d,%d,%d,%d,%d\n"),Id,Rig->Bones.Num(),Rig->Mapped,
            Rig->MissingJoints.Num(),Rig->Controls.Num(),Rig->BoundInputs.Num(),Rig->Controls.Num()-Rig->BoundInputs.Num());
        Bindings&=Rig->Mapped+Rig->MissingJoints.Num()==Rig->Bones.Num()&&Rig->BoundInputs.Num()==21;
        for(const auto& Name:Rig->MissingJoints)
            Details+=FString::Printf(TEXT("%d,joint,%s\n"),Id,*Name);
        for(const auto& Item:Rig->Controls)if(!Rig->BoundInputs.Contains(Item.Value))
            Details+=FString::Printf(TEXT("%d,control,%s\n"),Id,*Item.Key);
        Surfaces&=P.SkinDetail && P.Skin->GetMaterial(0)==P.SkinDetail &&
            FMath::IsNearlyEqual(P.SkinDetail->K2_GetScalarParameterValue(TEXT("Smile")),P.Grin,.001f)&&
            FMath::IsNearlyEqual(P.SkinDetail->K2_GetScalarParameterValue(TEXT("Flush")),P.Flush,.001f)&&
            FMath::IsNearlyEqual(P.SkinDetail->K2_GetScalarParameterValue(TEXT("Brow")),P.Brow,.001f);
        EyeOK&=P.EyeIndices.Num()==444&&P.Skin->GetMaterial(1)&&P.Skin->GetMaterial(1)->GetName()==TEXT("M_WardEye");
        int Teeth=0,Gums=0;
        for(const auto& UV:P.DepthUV){Teeth+=UV.Y>0;Gums+=UV.Y<0;}
        Regions&=Teeth==1503&&Gums==297&&P.TongueVertices.Num()==135&&P.DepthUV.Num()==P.Neutral.Num();
    }
    Check(TEXT("RigBindings"),Bindings);
    Check(TEXT("SurfaceParams"),Surfaces);
    Check(TEXT("EyeShader"),EyeOK);
    Check(TEXT("OralRegions"),Regions);
    const auto Stamp=FDateTime::UtcNow();
    Check(TEXT("CaptureLifetime"),FWardRig::FreshCapture(Stamp,Stamp-FTimespan::FromMilliseconds(749))
        &&!FWardRig::FreshCapture(Stamp,Stamp-FTimespan::FromMilliseconds(750))
        &&FWardRig::FreshCapture(Stamp,Stamp+FTimespan::FromMilliseconds(16))
        &&!FWardRig::FreshCapture(Stamp,Stamp+FTimespan::FromMilliseconds(51))
        &&!FWardRig::FreshCapture(Stamp,Stamp+FTimespan::FromSeconds(1)));
    // Drive a synthetic smile through the ordinary game input, then change
    // roles. A previous player's face must return to autonomous animation.
    const FString TestPath=FPaths::ProjectSavedDir()/TEXT("SyntheticExpression.bin");
    float Stream[21]{};
    Stream[4]=Stream[14]=.965f;Stream[1]=.87f;Stream[11]=.03f;
    TArray<uint8> Bytes;
    Bytes.Append(reinterpret_cast<const uint8*>(Stream),sizeof(Stream));
    bool RouteOK=true,DetachOK=true,NoFile=true;
    bool Precision=true;
    for(int SampleIndex=0;SampleIndex<12;++SampleIndex){
        const auto BeforeStamp=FDateTime::UtcNow();
        Precision&=FFileHelper::SaveArrayToFile(Bytes,*TestPath);
        const auto Actual=FWardRig::CaptureTimestamp(TestPath);
        Precision&=(Actual-BeforeStamp).GetTotalMilliseconds()>-50.
                 && FWardRig::FreshCapture(FDateTime::UtcNow(),Actual);
    }
    Check(TEXT("CapturePrecision"),Precision);
    FString CaptureReport=TEXT("Player,Slot,Style,Smile,LeftEye,RightEye\n");
    for(int JobIndex:{0,1,2,0}){
        Fresh(JobIndex);
        RouteOK&=FFileHelper::SaveArrayToFile(Bytes,*TestPath);
        for(int Slot=0;Slot<6;Slot++){
            auto& Person=People[Slot];
            auto& TestRig=Rigs[Person.Portrait];
            if(!TestRig){RouteOK=false;continue;}
            const FString OldPath=TestRig->Input;
            TestRig->Input=TestPath;
            Person.LastFace=-1;AnimateFace(Slot);
            CaptureReport+=FString::Printf(TEXT("%d,%d,%d,%.4f,%.4f,%.4f\n"),JobIndex,Slot,Person.Portrait,Person.Grin,Person.Lids[0],Person.Lids[1]);
            if(Slot==0)RouteOK&=FMath::IsNearlyEqual(Person.Grin,.965f,.001f)
                &&Person.Lids[0]>.86f&&Person.Lids[1]<.04f;
            else DetachOK&=Person.Grin<.5f;
            TestRig->Input=OldPath;
        }
        auto& Primary=People[0];
        auto& Rig=Rigs[Primary.Portrait];
        if(!Rig){NoFile=false;continue;}
        const FString Prev=Rig->Input;
        Rig->Input=TestPath;
        IFileManager::Get().Delete(*TestPath);
        Primary.LastFace=-1;AnimateFace(0);
        NoFile&=Primary.Grin<.5f;
        Rig->Input=Prev;
    }
    FFileHelper::SaveStringToFile(CaptureReport,*(FPaths::ProjectSavedDir()/TEXT("CaptureRoute.csv")));
    Check(TEXT("CaptureRoute"),RouteOK);
    Check(TEXT("CaptureDetach"),DetachOK);
    Check(TEXT("CaptureLoss"),NoFile);
    FFileHelper::SaveStringToFile(Inventory,*(FPaths::ProjectSavedDir()/TEXT("RigBindings.csv")));
    FFileHelper::SaveStringToFile(Details,*(FPaths::ProjectSavedDir()/TEXT("Unassigned.csv")));
    FFileHelper::SaveStringToFile(Seam,*(FPaths::ProjectSavedDir()/TEXT("NeckRim.csv")));
    FFileHelper::SaveStringToFile(Measurements,*(FPaths::ProjectSavedDir()/TEXT("ExpressionDelta.csv")));
    FFileHelper::SaveStringToFile(Result,*(FPaths::ProjectSavedDir()/TEXT("Cases.txt")));
}
