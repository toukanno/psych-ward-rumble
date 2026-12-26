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
    auto Travel=[](V Pos,V Goal){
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
    Check(TEXT("Cleanup"),Curtain->IsHidden()&&Shots.Num()==0&&!CallState&&Points[1]==0);
    Practice=true;Left=.01f;Points[0]=6;Award(0);Play(.02f);
    Check(TEXT("Practice"),Mode==1&&Left==.01f&&Points[0]==7);
    Practice=false;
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
    FFileHelper::SaveStringToFile(Seam,*(FPaths::ProjectSavedDir()/TEXT("NeckRim.csv")));
    FFileHelper::SaveStringToFile(Measurements,*(FPaths::ProjectSavedDir()/TEXT("ExpressionDelta.csv")));
    FFileHelper::SaveStringToFile(Result,*(FPaths::ProjectSavedDir()/TEXT("Cases.txt")));
}
