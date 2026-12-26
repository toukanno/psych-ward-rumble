// -WardTest 専用。開始条件を固定し、本番と同じ移動・衝突・反射処理を通してから撮影する。
bool AWardHUD::StageComedy(int Scene)
{
    if (!Test || Scene<0 || Scene>=6) return false;
    ReviewMoment=Scene==5;
    Practice=false;
    Lead=3;
    BeginRound(Scene==1 ? 0 : (Scene==3 || Scene==4) ? 2 : 1);
    ShoulderView=false;
    NextCall=-1;
    for (auto &P:People) P.Fire=P.Power=10;
    if (Scene==0 || Scene==5)
    {
        auto &Nurse=People[0];
        Nurse.P=V(165,470,0);
        Nurse.Drive=V(0,1,0);
        Nurse.V=Nurse.Drive*1640.;
        Nurse.Dash=.31f;
        for (int Frame=0; Frame<24; ++Frame)
        {
            Play(.025f);
            if (ReviewMoment) RecordMoment();
        }
        if (Nurse.SpecialHit || Nurse.Dash>0) return false;
        for (int J=0; J<WardCargo::Count; ++J) if (!Cargo[J].Body) return false;
        if (ReviewMoment) FinishRound();
        return true;
    }
    if (Scene==1)
    {
        for (int I=0; I<6; ++I)
            People[I].P=V(I<3 ? -118 : 118, (I%3-1)*194, 0);
        Patrol.Advance(11.32,Left,false,0);
        Play(.016f);
        return Patrol.Quiet() && !CallState && Shots.IsEmpty();
    }
    if (Scene==2)
    {
        People[0].P=V::ZeroVector;
        People[3].P=V(-245,0,0);
        if (!People[0].Quilt.Start(People[0].Job,180.)) return false;
        auto *Pillow=Root();
        DressShot(Pillow,0);
        Shots.Add({Pillow,V(-80,0,114),V(1280,0,0),3,0});
        Play(.02f);
        Play(.035f);
        return Shots.Num()==1 && Shots[0].Reflected && Shots[0].Owner==0 &&
               People[0].Quilt.Impact>0 && People[0].HP==100;
    }
    People[0].P=V(-360,0,0);
    People[3].P=V(Scene==3 ? 85 : 282,0,0);
    auto *Stamp=Root();
    DressShot(Stamp,-2);
    Shots.Add({Stamp,V::ZeroVector,V::ZeroVector,-2,.50f,0});
    Play(.03f);
    return Shots.Num()==1 && Shots[0].Landed && Shots[0].Connected==(Scene==3) &&
           People[3].HP==(Scene==3 ? 66 : 100);
}

void AWardHUD::DrawComedyQA()
{
    static const TCHAR *Names[] = {
        TEXT("ComicSpill"), TEXT("ComicPatrol"), TEXT("ComicQuilt"),
        TEXT("ComicApproved"), TEXT("ComicRejected"), TEXT("ComicReplay")
    };
    constexpr int Hold=12;
    const int Scene=ComedyFrame/Hold, Beat=ComedyFrame%Hold;
    if (FScreenshotRequest::IsScreenshotRequested()) { Show(); return; }
    if (Scene>=int(UE_ARRAY_COUNT(Names)))
    {
        ResetMoments();
        FPlatformMisc::RequestExit(false);
        return;
    }
    if (!Beat)
    {
        bool Valid=StageComedy(Scene);
        Dividers->SetActorHiddenInGame(false);
        Dividers->SetActorScale3D(V(1,1,.23));
        Ceiling->SetActorHiddenInGame(true);
        if (Scene==5)
        {
            Valid=Valid && Highlights && Highlights->Film.Best==WardMoment::Kind::Spill &&
                  Highlights->Film.Ready();
            if (Valid)
            {
                ToggleMoment();
                Valid=ViewingMoment();
                if (Valid)
                {
                    const auto &Tape=Highlights->Film;
                    Highlights->Elapsed=(Tape.At+.28-Tape.Clip.front().Second)/WardMoment::PlaybackSpeed;
                    StepMoment(0.f);
                    Valid=ViewingMoment() && !Highlights->Copies.IsEmpty();
                }
            }
        }
        else
        {
            V Center(0,0,95), Offset(-510,-100,510);
            if (Scene==0) { Center=V(165,620,132); Offset=V(-362,-327,278); }
            if (Scene==2) { Center=V(-106,0,103); Offset=V(-125,-383,150); }
            if (Scene==3 || Scene==4) { Center=V(-44,0,65); Offset=V(-164,-526,404); }
            Cam->GetCameraComponent()->SetFieldOfView(72);
            Cam->SetActorLocationAndRotation(Center+Offset,(-Offset).Rotation());
        }
        if (!Valid)
        {
            UE_LOG(LogTemp, Error, TEXT("WardTest could not stage %s"), Names[Scene]);
            FPlatformMisc::RequestExit(false);
            return;
        }
        const R Still=R::ZeroRotator;
        for (int I=0; I<6; ++I) AnimateFace(I,&Still);
        UpdateAtmosphere();
    }
    // カメラ変更後、時間方向のアンチエイリアスが落ち着くまで同じ姿勢を保持。
    Show();
    if (Beat==8)
        FScreenshotRequest::RequestScreenshot(FString(Names[Scene])+TEXT(".png"),true,false);
    ++ComedyFrame;
}
