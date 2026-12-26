// 直近の姿勢と小道具のみをメモリに保持。カメラ映像・顔入力・音声・キー入力は保存しない。
struct FWardHighlights
{
    struct Fighter
    {
        FTransform Body, Limbs[8], Quilt;
        bool Hidden=false, Cart=false, Guard=false;
        double Cloth=0.;
    };
    struct Prop
    {
        int Model;
        FTransform Pose;
    };
    struct Frame
    {
        Fighter Players[6];
        FTransform CurtainPose;
        bool CurtainVisible=false;
        TArray<Prop> Props;
    };
    WardMoment::Tape<Frame> Film;
    V Focus=V::ZeroVector;
    Frame FinalPose;
    TArray<AActor*> Concealed;
    TMap<int,TArray<AActor*>> Copies;
    bool Playing=false;
    double Elapsed=0.;
    int LastSample=-1;

    static Fighter Capture(const FContender &F, bool Hidden)
    {
        Fighter Out;
        Out.Hidden=Hidden;
        Out.Body=F.Body->GetActorTransform();
        Out.Cloth=F.Secondary.Offset;
        for(int K=0;K<2;++K)
        {
            Out.Limbs[K]=F.Arms[K]->GetRelativeTransform();
            Out.Limbs[K+2]=F.Elbows[K]->GetRelativeTransform();
            Out.Limbs[K+4]=F.Legs[K]->GetRelativeTransform();
            Out.Limbs[K+6]=F.Knees[K]->GetRelativeTransform();
        }
        Out.Cart=F.Cart && F.Cart->IsVisible();
        Out.Guard=F.QuiltRoot && F.QuiltRoot->IsVisible();
        Out.Quilt=F.QuiltRoot ? F.QuiltRoot->GetRelativeTransform() : FTransform::Identity;
        return Out;
    }
    static void ShowActor(FContender &F,const Fighter &In)
    {
        F.Body->SetActorHiddenInGame(In.Hidden);
        F.Body->SetActorTransform(In.Body);
        for(int K=0;K<2;++K)
        {
            F.Arms[K]->SetRelativeTransform(In.Limbs[K]);
            F.Elbows[K]->SetRelativeTransform(In.Limbs[K+2]);
            F.Legs[K]->SetRelativeTransform(In.Limbs[K+4]);
            F.Knees[K]->SetRelativeTransform(In.Limbs[K+6]);
        }
        F.SkinArms(In.Cloth);
        if(F.Cart) F.Cart->SetVisibility(In.Cart,true);
        if(F.QuiltRoot)
        {
            F.QuiltRoot->SetVisibility(In.Guard,true);
            F.QuiltRoot->SetRelativeTransform(In.Quilt);
        }
    }
    const TCHAR *Caption() const
    {
        switch(Film.Best)
        {
            case WardMoment::Kind::Spill: return TEXT("急停止、枕は止まれず");
            case WardMoment::Kind::Return: return TEXT("布団返し！  枕を返送");
            case WardMoment::Kind::Rejected: return TEXT("巨大ハンコ、要再提出");
            case WardMoment::Kind::Approved: return TEXT("巨大ハンコ、承認済");
            case WardMoment::Kind::Fountain: return TEXT("枕が12個、飛び出しました");
            case WardMoment::Kind::Patrol: return TEXT("院長巡回  全員、何事もなかった顔");
            case WardMoment::Kind::Knockout: return TEXT("会心の一撃");
            default: return TEXT("今夜の攻防");
        }
    }
};

void AWardHUD::ResetMoments()
{
    if(ViewingMoment()) ToggleMoment();
    Highlights.Reset();
}

void AWardHUD::MarkMoment(WardMoment::Kind Event,V Focus)
{
    if ((Test && !ReviewMoment) || Series || Practice) return;
    if (!Highlights) Highlights=MakeShared<FWardHighlights>();
    if (Highlights->Film.Mark(Event,RoundTime)) Highlights->Focus=Focus;
}

void AWardHUD::RecordMoment()
{
    if((Test && !ReviewMoment) || Series || Practice) return;
    if(!Highlights) Highlights=MakeShared<FWardHighlights>();
    auto &Film=Highlights->Film;
    if(Mode!=2 && !Film.Due(RoundTime)) return;
    if(Mode==2 && Film.Best==WardMoment::Kind::None)
        MarkMoment(WardMoment::Kind::Rally,People[0].P);
    FWardHighlights::Frame Frame;
    for(int I=0;I<6;++I)
        Frame.Players[I]=FWardHighlights::Capture(People[I],Private(I));
    Frame.CurtainVisible=!Curtain->IsHidden();
    Frame.CurtainPose=Curtain->GetActorTransform();
    // 見返す時には元の飛翔物が破棄済みのため、アクターの参照は残さない。
    for(int I=0;I<18;++I)
        if(Cargo[I].Body)
            Frame.Props.Add({3+I%3,Cargo[I].Body->GetActorTransform()});
    for(const auto &S:Shots)
    {
        if(S.Body->IsHidden() || Frame.Props.Num()>=64) continue;
        const int Model=S.Owner<0 ? S.Owner : S.Reflected ? 0 : People[S.Owner].Job;
        Frame.Props.Add({Model,S.Body->GetActorTransform()});
    }
    Film.Add(RoundTime,Frame,Mode==2);
}

bool AWardHUD::ViewingMoment() const
{
    return Highlights && Highlights->Playing;
}

void AWardHUD::ToggleMoment()
{
    if(!Highlights || !Highlights->Film.Ready()) return;
    auto &H=*Highlights;
    if(H.Playing)
    {
        for(auto &Batch:H.Copies)
            for(AActor *Actor:Batch.Value) Actor->Destroy();
        H.Copies.Reset();
        for(auto *Actor:H.Concealed) Actor->SetActorHiddenInGame(false);
        H.Concealed.Reset();
        for(int I=0;I<6;++I) FWardHighlights::ShowActor(People[I],H.FinalPose.Players[I]);
        Curtain->SetActorTransform(H.FinalPose.CurtainPose);
        Curtain->SetActorHiddenInGame(!H.FinalPose.CurtainVisible);
        H.Playing=false;
        return;
    }
    if(Mode!=2) return;
    for(int I=0;I<6;++I)
        H.FinalPose.Players[I]=FWardHighlights::Capture(People[I],People[I].Body->IsHidden());
    H.FinalPose.CurtainVisible=!Curtain->IsHidden();
    H.FinalPose.CurtainPose=Curtain->GetActorTransform();
    auto Hide=[&](AActor *Actor)
    {
        if(Actor && !Actor->IsHidden())
        {
            H.Concealed.Add(Actor);
            Actor->SetActorHiddenInGame(true);
        }
    };
    for(const auto &S:Shots) Hide(S.Body);
    for(const auto &Item:Cargo) Hide(Item.Body);
    H.Elapsed=0.;
    H.LastSample=-1;
    H.Playing=true;
    // 定点俯瞰。試合終了時のカメラが離れていても該当地点を中心に収める。
    Ceiling->SetActorHiddenInGame(true);
    Dividers->SetActorScale3D(V(1,1,.23));
    Cam->GetCameraComponent()->SetFieldOfView(74);
    const V Center(H.Focus.X,H.Focus.Y,85.);
    const V Eye=Center+V(-405.,0.,710.);
    Cam->SetActorLocationAndRotation(Eye,(Center-Eye).Rotation());
}

void AWardHUD::StepMoment(float Dt)
{
    auto &H=*Highlights;
    if(H.Elapsed>H.Film.Length()+.25)
    {
        ToggleMoment();
        return;
    }
    const int Sample=int(H.Film.Index(H.Elapsed));
    H.Elapsed+=Dt;
    if(H.LastSample==Sample) return;
    H.LastSample=Sample;
    const auto &Frame=H.Film.Clip[Sample].Scene;
    for(int I=0;I<6;++I) FWardHighlights::ShowActor(People[I],Frame.Players[I]);
    Curtain->SetActorTransform(Frame.CurtainPose);
    Curtain->SetActorHiddenInGame(!Frame.CurtainVisible);
    // 同じ姿の小道具を使い回す。試合用の Shots 配列や得点処理には加えない。
    for(auto &Batch:H.Copies)
        for(auto *Actor:Batch.Value) Actor->SetActorHiddenInGame(true);
    TMap<int,int> Counts;
    for(const auto &Prop:Frame.Props)
    {
        auto &Batch=H.Copies.FindOrAdd(Prop.Model);
        const int N=Counts.FindOrAdd(Prop.Model)++;
        if(N==Batch.Num())
        {
            auto *Actor=Root();
            if(Prop.Model>=3)
                WardCargo::Pillow(Prop.Model-3,[&](V Size,int Color,int Shape){
                    Part(Actor,V::ZeroVector,Size,Color,Shape);
                });
            else if(Prop.Model==-3)
                Part(Actor,V::ZeroVector,{63,39,23},N%2 ? Snow : 0xf498ad,1);
            else
                DressShot(Actor,Prop.Model);
            Batch.Add(Actor);
        }
        Batch[N]->SetActorTransform(Prop.Pose);
        Batch[N]->SetActorHiddenInGame(false);
    }
}
